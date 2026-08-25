#!/usr/bin/env python3
"""Sanity-check PROTON Multiboot kernel, GRUB loader and ISO."""

from __future__ import annotations

import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, "build")


def fail(msg: str) -> None:
    print(f"FAIL: {msg}")
    sys.exit(1)


def ok(msg: str) -> None:
    print(f"  ok  {msg}")


def find_multiboot(data: bytes) -> int:
    magic = struct.pack("<I", 0x1BADB002)
    limit = min(len(data), 8192)
    for off in range(0, limit - 12, 4):
        if data[off : off + 4] == magic:
            flags, checksum = struct.unpack_from("<II", data, off + 4)
            if (0x1BADB002 + flags + checksum) & 0xFFFFFFFF == 0:
                return off
    return -1


def main() -> int:
    elf_path = os.path.join(BUILD, "proton.elf")
    bin_path = os.path.join(BUILD, "proton.bin")
    grub_path = os.path.join(BUILD, "grub.bin")
    iso_path = os.path.join(BUILD, "proton.iso")

    for p in (elf_path, bin_path, grub_path, iso_path):
        if not os.path.isfile(p):
            fail(f"missing {p} — run make first")

    elf = open(elf_path, "rb").read()
    if elf[:4] != b"\x7fELF":
        fail("proton.elf is not ELF")
    if elf[4] != 1:
        fail("proton.elf is not ELF32")
    if elf[18:20] != b"\x03\x00":  # EM_386 little
        fail(f"proton.elf machine is not i386 ({elf[18:20]!r})")
    ok(f"proton.elf is ELF32 i386 ({len(elf)} bytes)")

    off = find_multiboot(elf)
    if off < 0:
        fail("Multiboot header not found in first 8 KiB of ELF")
    ok(f"Multiboot header at ELF offset 0x{off:x} (magic 0x1BADB002)")

    raw = open(bin_path, "rb").read()
    offb = find_multiboot(raw)
    if offb < 0:
        fail("Multiboot header not found in proton.bin")
    ok(f"proton.bin {len(raw)} bytes, Multiboot at 0x{offb:x}")

    grub = open(grub_path, "rb").read()
    if len(grub) > 0x4000:
        fail(f"GRUB loader too large: {len(grub)}")
    ok(f"GRUB loader {len(grub)} bytes")

    iso = open(iso_path, "rb").read()
    if iso[16 * 2048 + 1 : 16 * 2048 + 6] != b"CD001":
        fail("ISO PVD missing CD001")
    if iso[17 * 2048 + 7 : 17 * 2048 + 30] != b"EL TORITO SPECIFICATION":
        fail("ISO El Torito BRVD missing")
    catalog = 19 * 2048
    if iso[catalog] != 0x01 or iso[catalog + 30] != 0x55 or iso[catalog + 31] != 0xAA:
        fail("El Torito validation entry bad")
    if iso[catalog + 32] != 0x88:
        fail("El Torito default entry not bootable")
    sector_count = struct.unpack_from("<H", iso, catalog + 32 + 6)[0]
    boot_lba = struct.unpack_from("<I", iso, catalog + 32 + 8)[0]
    ok(f"ISO {len(iso)} bytes, El Torito LBA={boot_lba} sectors={sector_count}")

    boot = iso[boot_lba * 2048 : boot_lba * 2048 + 0x4000]
    if boot[0x3FF0:0x3FF4] != b"PROT":
        fail(f"boot image header magic {boot[0x3FF0:0x3FF4]!r}")
    ksz = struct.unpack_from("<I", boot, 0x3FF4)[0]
    if ksz != len(raw):
        fail(f"patched kernel size {ksz} != proton.bin {len(raw)}")
    ok(f"boot image embeds kernel ({ksz} bytes) after GRUB")

    print("PROTON image verification passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
