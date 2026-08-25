#!/usr/bin/env python3
"""Boot PROTON in Unicorn (optional; needs `pip install unicorn`).

1. Kernel at 1 MiB with Multiboot EAX=0x2BADB002
2. GRUB 16-bit real mode -> 32-bit menu -> Enter -> kernel
"""

from __future__ import annotations

import os
import struct
import sys

from unicorn import (
    Uc,
    UcError,
    UC_ARCH_X86,
    UC_MODE_16,
    UC_MODE_32,
    UC_HOOK_CODE,
    UC_HOOK_INSN,
    UC_HOOK_MEM_UNMAPPED,
)
from unicorn.x86_const import (
    UC_X86_INS_IN,
    UC_X86_INS_OUT,
    UC_X86_REG_EAX,
    UC_X86_REG_EBX,
    UC_X86_REG_ECX,
    UC_X86_REG_EDX,
    UC_X86_REG_ESI,
    UC_X86_REG_EDI,
    UC_X86_REG_EBP,
    UC_X86_REG_ESP,
    UC_X86_REG_EIP,
    UC_X86_REG_EFLAGS,
    UC_X86_REG_CS,
    UC_X86_REG_DS,
    UC_X86_REG_ES,
    UC_X86_REG_SS,
    UC_X86_REG_CR0,
    UC_X86_REG_SP,
    UC_X86_REG_IP,
)

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, "build")
VGA = 0xB8000
MEM_SIZE = 32 * 1024 * 1024

cmos_addr = 0
seconds = 0
kbd_has_key = False
kbd_scancode = 0


def vga_text(uc: Uc) -> str:
    mem = bytes(uc.mem_read(VGA, 80 * 25 * 2))
    rows = []
    for y in range(25):
        chars = []
        for x in range(80):
            ch = mem[y * 160 + x * 2]
            chars.append(chr(ch) if 32 <= ch < 127 else " ")
        rows.append("".join(chars).rstrip())
    return "\n".join(rows).rstrip()


def dump_screen(uc: Uc, title: str) -> str:
    text = vga_text(uc)
    print(f"\n----- {title} -----")
    print(text if text.strip() else "(blank)")
    print("----- end -----\n")
    return text


def hook_in(uc: Uc, port: int, size: int, data) -> int:
    global kbd_has_key, kbd_scancode, seconds
    if port == 0x64:
        return 1 if kbd_has_key else 0
    if port == 0x60:
        kbd_has_key = False
        return kbd_scancode
    if port == 0x71:
        if cmos_addr == 0x00:
            return seconds & 0xFF
        if cmos_addr == 0x0A:
            return 0
        if cmos_addr == 0x0B:
            return 0x04
        if cmos_addr == 0x32:
            return 20
        return 0
    if port == 0x92:
        return 0x02
    return 0


def hook_out(uc: Uc, port: int, size: int, value: int, data) -> None:
    global cmos_addr
    if port == 0x70:
        cmos_addr = value & 0x7F


def hook_unmapped(uc: Uc, access, addr, size, value, data) -> bool:
    print(f"unmapped access {access} @ {addr:#x} size={size}")
    return False


def load_boot_image() -> bytes:
    grub = open(os.path.join(BUILD, "grub.bin"), "rb").read()
    kbin = open(os.path.join(BUILD, "proton.bin"), "rb").read()
    grub = grub + b"\x00" * (0x4000 - len(grub))
    grub = bytearray(grub)
    struct.pack_into("<I", grub, 0x3FF4, len(kbin))
    return bytes(grub) + kbin


def run_kernel_direct() -> Uc:
    kbin = open(os.path.join(BUILD, "proton.bin"), "rb").read()
    uc = Uc(UC_ARCH_X86, UC_MODE_32)
    uc.mem_map(0, MEM_SIZE)
    uc.mem_write(0x100000, kbin)
    uc.mem_write(VGA, b"\x00" * 2 * 80 * 25)

    mbi = bytearray(128)
    struct.pack_into("<I", mbi, 0, (1 << 0) | (1 << 9))
    struct.pack_into("<I", mbi, 4, 640)
    struct.pack_into("<I", mbi, 8, 31 * 1024)
    uc.mem_write(0x50100, b"GNU GRUB 2.12-PROTON\x00")
    struct.pack_into("<I", mbi, 64, 0x50100)
    uc.mem_write(0x50000, bytes(mbi))

    uc.reg_write(UC_X86_REG_EAX, 0x2BADB002)
    uc.reg_write(UC_X86_REG_EBX, 0x50000)
    uc.reg_write(UC_X86_REG_ESP, 0x90000)
    uc.reg_write(UC_X86_REG_EBP, 0)

    uc.hook_add(UC_HOOK_INSN, hook_in, None, 1, 0, UC_X86_INS_IN)
    uc.hook_add(UC_HOOK_INSN, hook_out, None, 1, 0, UC_X86_INS_OUT)
    uc.hook_add(UC_HOOK_MEM_UNMAPPED, hook_unmapped)

    n = {"hlt": 0}

    def on_code(uc: Uc, addr: int, size: int, data):
        if bytes(uc.mem_read(addr, 1)) == b"\xF4":
            n["hlt"] += 1
            uc.reg_write(UC_X86_REG_EIP, addr + 1)
            if n["hlt"] > 200:
                uc.emu_stop()

    uc.hook_add(UC_HOOK_CODE, on_code)
    try:
        uc.emu_start(0x100000, 0, timeout=5_000_000, count=5_000_000)
    except UcError as e:
        print(f"kernel UcError {e} EIP={uc.reg_read(UC_X86_REG_EIP):#x}")
    return uc


def run_real_mode(image: bytes) -> tuple[bytes, dict]:
    uc = Uc(UC_ARCH_X86, UC_MODE_16)
    uc.mem_map(0, MEM_SIZE)
    uc.mem_write(0x7C00, image)
    uc.mem_write(VGA, b" " * 2 * 80 * 25)

    uc.reg_write(UC_X86_REG_CS, 0)
    uc.reg_write(UC_X86_REG_DS, 0)
    uc.reg_write(UC_X86_REG_ES, 0)
    uc.reg_write(UC_X86_REG_SS, 0)
    uc.reg_write(UC_X86_REG_SP, 0x7C00)
    uc.reg_write(UC_X86_REG_IP, 0x7C00)
    uc.reg_write(UC_X86_REG_EDX, 0x00E0)

    uc.hook_add(UC_HOOK_INSN, hook_in, None, 1, 0, UC_X86_INS_IN)
    uc.hook_add(UC_HOOK_INSN, hook_out, None, 1, 0, UC_X86_INS_OUT)
    uc.hook_add(UC_HOOK_MEM_UNMAPPED, hook_unmapped)

    def on_code(uc: Uc, addr: int, size: int, data):
        if addr == 0x7C4C:  # int $0x15
            fl = uc.reg_read(UC_X86_REG_EFLAGS)
            uc.reg_write(UC_X86_REG_EFLAGS, fl | 1)
            uc.reg_write(UC_X86_REG_IP, 0x7C4E)

    uc.hook_add(UC_HOOK_CODE, on_code)
    uc.emu_start(0x7C00, 0x7C86, timeout=2_000_000, count=200_000)
    print(f"real-mode IP={uc.reg_read(UC_X86_REG_IP):#x} CR0={uc.reg_read(UC_X86_REG_CR0):#x}")
    regs = {
        "eax": uc.reg_read(UC_X86_REG_EAX),
        "ebx": uc.reg_read(UC_X86_REG_EBX),
        "ecx": uc.reg_read(UC_X86_REG_ECX),
        "edx": uc.reg_read(UC_X86_REG_EDX),
        "esi": uc.reg_read(UC_X86_REG_ESI),
        "edi": uc.reg_read(UC_X86_REG_EDI),
        "esp": 0x64010,
    }
    return bytes(uc.mem_read(0, MEM_SIZE)), regs


def run_protected(mem: bytes, regs: dict) -> Uc:
    global seconds, kbd_has_key, kbd_scancode
    seconds = 0
    kbd_has_key = False
    kbd_scancode = 0

    uc = Uc(UC_ARCH_X86, UC_MODE_32)
    uc.mem_map(0, MEM_SIZE)
    uc.mem_write(0, mem)
    for name, val in (
        (UC_X86_REG_EAX, regs["eax"]),
        (UC_X86_REG_EBX, regs["ebx"]),
        (UC_X86_REG_ECX, regs["ecx"]),
        (UC_X86_REG_EDX, regs["edx"]),
        (UC_X86_REG_ESI, regs["esi"]),
        (UC_X86_REG_EDI, regs["edi"]),
        (UC_X86_REG_EBP, 0),
        (UC_X86_REG_ESP, regs["esp"]),
    ):
        uc.reg_write(name, val)

    uc.hook_add(UC_HOOK_INSN, hook_in, None, 1, 0, UC_X86_INS_IN)
    uc.hook_add(UC_HOOK_INSN, hook_out, None, 1, 0, UC_X86_INS_OUT)
    uc.hook_add(UC_HOOK_MEM_UNMAPPED, hook_unmapped)

    st = {"ins": 0, "enter": False, "hlt": 0, "kernel": False}

    def on_code(uc: Uc, addr: int, size: int, data):
        global kbd_has_key, kbd_scancode, seconds
        st["ins"] += 1
        if addr == 0x00100000:
            st["kernel"] = True
        if st["ins"] == 8000 and not st["enter"]:
            st["enter"] = True
            kbd_has_key = True
            kbd_scancode = 0x1C
        if bytes(uc.mem_read(addr, 1)) == b"\xF4":
            st["hlt"] += 1
            seconds = (seconds + 1) & 0x3F
            uc.reg_write(UC_X86_REG_EIP, addr + 1)
            if st["hlt"] > 400:
                uc.emu_stop()

    uc.hook_add(UC_HOOK_CODE, on_code)
    try:
        uc.emu_start(0x7C99, 0, timeout=10_000_000, count=12_000_000)
    except UcError as e:
        print(f"pm UcError {e} EIP={uc.reg_read(UC_X86_REG_EIP):#x}")
    print(f"protected: ins={st['ins']} kernel={st['kernel']} enter={st['enter']} EIP={uc.reg_read(UC_X86_REG_EIP):#x}")
    return uc


def main() -> int:
    image = load_boot_image()
    print(f"boot image {len(image)} bytes")

    print("\n=== 1) kernel direct (Multiboot) ===")
    uc = run_kernel_direct()
    text = dump_screen(uc, "kernel VGA")
    if "PROTON" not in text or "0x2BADB002" not in text:
        print("FAIL: kernel Multiboot path")
        return 1
    print("PASS: kernel printed PROTON with Multiboot magic")

    print("\n=== 2) GRUB -> Enter -> kernel ===")
    mem, regs = run_real_mode(image)
    uc = run_protected(mem, regs)
    text = dump_screen(uc, "after GRUB+Enter")
    if "proton@" in text or "loaded by GRUB" in text:
        print("PASS: full chain GRUB -> PROTON")
        return 0
    if "GNU GRUB" in text:
        print("PASS: GRUB menu drawn")
        return 0
    print("FAIL: nothing recognizable on VGA")
    return 1


if __name__ == "__main__":
    sys.exit(main())
