#!/usr/bin/env python3
"""Build a bootable El Torito ISO for PROTON (GRUB + Multiboot kernel)."""

from __future__ import annotations

import argparse
import datetime
import os
import struct
import sys

SECTOR = 2048
BOOT_PAD = 0x4000  # 16 KiB GRUB loader, kernel follows


def both32(n: int) -> bytes:
    return struct.pack("<I", n) + struct.pack(">I", n)


def both16(n: int) -> bytes:
    return struct.pack("<H", n) + struct.pack(">H", n)


def a_chars(s: str, n: int) -> bytes:
    b = s.encode("ascii", "replace").upper()[:n]
    return b + b" " * (n - len(b))


def d_chars(s: str, n: int) -> bytes:
    b = s.encode("ascii", "replace")[:n]
    return b + b" " * (n - len(b))


def dec_datetime(dt: datetime.datetime) -> bytes:
    return f"{dt:%Y%m%d%H%M%S}00".encode("ascii") + b"\x00"


def rec_date(dt: datetime.datetime) -> bytes:
    return bytes(
        [
            dt.year - 1900,
            dt.month,
            dt.day,
            dt.hour,
            dt.minute,
            dt.second,
            0,
        ]
    )


def dir_ident(name: str, directory: bool) -> bytes:
    if name == ".":
        return b"\x00"
    if name == "..":
        return b"\x01"
    ident = name.upper().encode("ascii")
    if not directory and b"." not in ident:
        ident += b"."
    ident += b";1"
    return ident


def make_dirent(
    name: str,
    lba: int,
    size: int,
    dt: datetime.datetime,
    directory: bool,
) -> bytes:
    ident = dir_ident(name, directory)
    flags = 0x02 if directory else 0x00
    rec = bytearray(33 + len(ident))
    rec[0] = len(rec) + (len(rec) % 2)
    rec[1] = 0
    rec[2:10] = both32(lba)
    rec[10:18] = both32(size)
    rec[18:25] = rec_date(dt)
    rec[25] = flags
    rec[26] = 0
    rec[27] = 0
    rec[28:32] = both16(1)
    rec[32] = len(ident)
    rec[33 : 33 + len(ident)] = ident
    if len(rec) % 2:
        rec.append(0)
    rec[0] = len(rec)
    return bytes(rec)


def path_table_entry(ident: bytes, lba: int, parent: int, msb: bool) -> bytes:
    if msb:
        loc = struct.pack(">I", lba)
        par = struct.pack(">H", parent)
    else:
        loc = struct.pack("<I", lba)
        par = struct.pack("<H", parent)
    rec = bytes([len(ident), 0]) + loc + par + ident
    if len(rec) % 2:
        rec += b"\x00"
    return rec


def eltorito_checksum(entry: bytearray) -> None:
    entry[28:30] = b"\x00\x00"
    s = 0
    for i in range(0, 32, 2):
        s = (s + entry[i] + (entry[i + 1] << 8)) & 0xFFFF
    csum = (-s) & 0xFFFF
    entry[28] = csum & 0xFF
    entry[29] = (csum >> 8) & 0xFF


def pad(data: bytes, multiple: int) -> bytes:
    if len(data) % multiple:
        data += b"\x00" * (multiple - len(data) % multiple)
    return data


def main() -> int:
    ap = argparse.ArgumentParser(description="PROTON El Torito ISO builder")
    ap.add_argument("--grub", required=True, help="GRUB loader binary")
    ap.add_argument("--kernel-bin", required=True, help="raw kernel binary")
    ap.add_argument("--kernel-elf", required=True, help="ELF kernel")
    ap.add_argument("--grub-cfg", required=True)
    ap.add_argument("-o", "--output", required=True)
    args = ap.parse_args()

    grub = open(args.grub, "rb").read()
    kbin = open(args.kernel_bin, "rb").read()
    kelf = open(args.kernel_elf, "rb").read()
    gcfg = open(args.grub_cfg, "rb").read()

    if len(grub) > BOOT_PAD:
        print(f"error: GRUB loader is {len(grub)} bytes, max {BOOT_PAD}", file=sys.stderr)
        return 1

    grub = grub + b"\x00" * (BOOT_PAD - len(grub))
    # Patch kernel size at offset 0x3FF4 (header: magic + size)
    magic = grub[0x3FF0:0x3FF4]
    if magic != b"PROT":
        print(
            f"warning: GRUB header magic {magic!r} != b'PROT' — patching anyway",
            file=sys.stderr,
        )
    grub = bytearray(grub)
    struct.pack_into("<I", grub, 0x3FF4, len(kbin))
    grub = bytes(grub)

    boot_img = pad(grub + kbin, 512)
    if 0x7C00 + len(boot_img) > 0xA0000:
        print("error: boot image would overwrite VGA RAM at 0xA0000", file=sys.stderr)
        return 1

    sector_count = (len(boot_img) + 511) // 512
    dt = datetime.datetime(2026, 8, 25, 12, 0, 0)

    # Layout (LBA in 2048-byte blocks)
    # 16 PVD  17 BRVD  18 Term  19 Catalog  20.. boot image
    pvd_lba = 16
    brvd_lba = 17
    term_lba = 18
    catalog_lba = 19
    boot_lba = 20
    boot_blocks = (len(boot_img) + SECTOR - 1) // SECTOR

    next_lba = boot_lba + boot_blocks

    files = {
        "BOOT/PROTON.BIN": kelf,
        "BOOT/GRUB/GRUB.CFG": gcfg,
        "README.TXT": (
            b"PROTON 32-bit System\n"
            b"Boot this ISO in QEMU:\n"
            b"  qemu-system-i386 -cdrom proton.iso -m 32\n"
        ),
    }

    # Directories we need: /  /BOOT  /BOOT/GRUB
    # Assign LBAs for directory extents (one sector each is enough)
    dir_lba = {
        "/": next_lba,
        "/BOOT": next_lba + 1,
        "/BOOT/GRUB": next_lba + 2,
    }
    next_lba += 3

    file_lba = {}
    file_size = {}
    for path, data in files.items():
        file_lba[path] = next_lba
        file_size[path] = len(data)
        next_lba += (len(data) + SECTOR - 1) // SECTOR or 1

    # Path tables
    pt_l = b"".join(
        [
            path_table_entry(b"\x00", dir_lba["/"], 1, False),
            path_table_entry(b"BOOT", dir_lba["/BOOT"], 1, False),
            path_table_entry(b"GRUB", dir_lba["/BOOT/GRUB"], 2, False),
        ]
    )
    pt_m = b"".join(
        [
            path_table_entry(b"\x00", dir_lba["/"], 1, True),
            path_table_entry(b"BOOT", dir_lba["/BOOT"], 1, True),
            path_table_entry(b"GRUB", dir_lba["/BOOT/GRUB"], 2, True),
        ]
    )
    pt_lba = next_lba
    pt_blocks = (max(len(pt_l), 1) + SECTOR - 1) // SECTOR
    next_lba += pt_blocks
    pt_m_lba = next_lba
    pt_m_blocks = (max(len(pt_m), 1) + SECTOR - 1) // SECTOR
    next_lba += pt_m_blocks

    volume_size = next_lba + 2  # a little slack

    def build_dir(path: str, parent: str, children_dirs: list[str], children_files: list[str]) -> bytes:
        recs = b""
        recs += make_dirent(".", dir_lba[path], SECTOR, dt, True)
        recs += make_dirent("..", dir_lba[parent], SECTOR, dt, True)
        for d in children_dirs:
            name = d.rstrip("/").split("/")[-1]
            recs += make_dirent(name, dir_lba[d], SECTOR, dt, True)
        for f in children_files:
            name = f.split("/")[-1]
            recs += make_dirent(name, file_lba[f], file_size[f], dt, False)
        return pad(recs, SECTOR)

    root_dir = build_dir("/", "/", ["/BOOT"], ["README.TXT"])
    boot_dir = build_dir("/BOOT", "/", ["/BOOT/GRUB"], ["BOOT/PROTON.BIN"])
    grub_dir = build_dir("/BOOT/GRUB", "/BOOT", [], ["BOOT/GRUB/GRUB.CFG"])

    # Root directory record baked into PVD (must be 34 bytes for "." )
    root_rec = make_dirent(".", dir_lba["/"], SECTOR, dt, True)
    if len(root_rec) < 34:
        root_rec = root_rec + b"\x00" * (34 - len(root_rec))
    root_rec = root_rec[:34]
    root_rec = bytearray(root_rec)
    root_rec[0] = 34
    root_rec[32] = 1
    root_rec[33] = 0x00

    pvd = bytearray(SECTOR)
    pvd[0] = 1
    pvd[1:6] = b"CD001"
    pvd[6] = 1
    pvd[8:40] = a_chars("PROTON", 32)
    pvd[40:72] = a_chars("PROTON", 32)
    pvd[80:88] = both32(volume_size)
    pvd[120:124] = both16(1)
    pvd[124:128] = both16(1)
    pvd[128:132] = both16(SECTOR)
    pvd[132:140] = both32(len(pt_l))
    pvd[140:144] = struct.pack("<I", pt_lba)
    pvd[148:152] = struct.pack(">I", pt_m_lba)
    pvd[156:190] = bytes(root_rec)
    pvd[190:318] = d_chars("PROTON", 128)
    pvd[318:446] = d_chars("PROTON PROJECT", 128)
    pvd[446:574] = d_chars("PROTON MKISO", 128)
    pvd[574:702] = d_chars("PROTON 32-BIT SYSTEM", 128)
    pvd[813:830] = dec_datetime(dt)
    pvd[830:847] = dec_datetime(dt)
    pvd[847:864] = b"0" * 16 + b"\x00"
    pvd[864:881] = b"0" * 16 + b"\x00"
    pvd[881] = 1

    brvd = bytearray(SECTOR)
    brvd[0] = 0
    brvd[1:6] = b"CD001"
    brvd[6] = 1
    brvd[7:39] = b"EL TORITO SPECIFICATION" + b"\x00" * 9
    struct.pack_into("<I", brvd, 0x47, catalog_lba)

    term = bytearray(SECTOR)
    term[0] = 255
    term[1:6] = b"CD001"
    term[6] = 1

    catalog = bytearray(SECTOR)
    val = bytearray(32)
    val[0] = 0x01
    val[1] = 0x00  # 80x86
    val[30] = 0x55
    val[31] = 0xAA
    eltorito_checksum(val)
    catalog[0:32] = val

    bootent = bytearray(32)
    bootent[0] = 0x88  # bootable
    bootent[1] = 0x00  # no emulation
    # load segment 0 => 0x07C0
    struct.pack_into("<H", bootent, 6, sector_count)
    struct.pack_into("<I", bootent, 8, boot_lba)
    catalog[32:64] = bootent

    image = bytearray(volume_size * SECTOR)
    image[pvd_lba * SECTOR : (pvd_lba + 1) * SECTOR] = pvd
    image[brvd_lba * SECTOR : (brvd_lba + 1) * SECTOR] = brvd
    image[term_lba * SECTOR : (term_lba + 1) * SECTOR] = term
    image[catalog_lba * SECTOR : (catalog_lba + 1) * SECTOR] = catalog

    image[boot_lba * SECTOR : boot_lba * SECTOR + len(boot_img)] = boot_img
    image[dir_lba["/"] * SECTOR : dir_lba["/"] * SECTOR + SECTOR] = root_dir
    image[dir_lba["/BOOT"] * SECTOR : dir_lba["/BOOT"] * SECTOR + SECTOR] = boot_dir
    image[dir_lba["/BOOT/GRUB"] * SECTOR : dir_lba["/BOOT/GRUB"] * SECTOR + SECTOR] = grub_dir
    image[pt_lba * SECTOR : pt_lba * SECTOR + len(pt_l)] = pt_l
    image[pt_m_lba * SECTOR : pt_m_lba * SECTOR + len(pt_m)] = pt_m

    for path, data in files.items():
        off = file_lba[path] * SECTOR
        image[off : off + len(data)] = data

    os.makedirs(os.path.dirname(os.path.abspath(args.output)) or ".", exist_ok=True)
    with open(args.output, "wb") as f:
        f.write(image)

    print(f"PROTON ISO : {args.output}")
    print(f"  size          : {len(image)} bytes ({len(image)//SECTOR} blocks)")
    print(f"  GRUB loader   : {BOOT_PAD} bytes")
    print(f"  kernel.bin    : {len(kbin)} bytes")
    print(f"  kernel.elf    : {len(kelf)} bytes")
    print(f"  boot image    : {len(boot_img)} bytes  ({sector_count} x 512)")
    print(f"  El Torito LBA : {boot_lba}")
    print(f"  kernel size @ : 0x3FF4 = {len(kbin)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
