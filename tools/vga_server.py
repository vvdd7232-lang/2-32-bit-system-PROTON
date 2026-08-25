#!/usr/bin/env python3
"""Live VGA of the real PROTON kernel + GRUB loader (Unicorn x86).

This is not a JS fake: it executes build/grub.bin + build/proton.bin
and streams physical memory at 0xB8000.
"""

from __future__ import annotations

import base64
import json
import os
import struct
import sys
import threading
import time
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, "build")
WEB = os.path.join(ROOT, "web")
VGA = 0xB8000
GFX = 0xA0000
VMODE = 0x7E00
VPAL = 0x7E10
VMOUSE = 0x7F00
MEM_SIZE = 32 * 1024 * 1024
BOOT_PAD = 0x4000

try:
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
except ImportError:
    print("Need unicorn:  python3 -m venv .venv && .venv/bin/pip install unicorn", file=sys.stderr)
    sys.exit(1)

KEYMAP = {
    "Escape": [0x01],
    "Digit1": [0x02], "Digit2": [0x03], "Digit3": [0x04], "Digit4": [0x05],
    "Digit5": [0x06], "Digit6": [0x07], "Digit7": [0x08], "Digit8": [0x09],
    "Digit9": [0x0A], "Digit0": [0x0B],
    "Minus": [0x0C], "Equal": [0x0D], "Backspace": [0x0E], "Tab": [0x0F],
    "KeyQ": [0x10], "KeyW": [0x11], "KeyE": [0x12], "KeyR": [0x13],
    "KeyT": [0x14], "KeyY": [0x15], "KeyU": [0x16], "KeyI": [0x17],
    "KeyO": [0x18], "KeyP": [0x19], "BracketLeft": [0x1A], "BracketRight": [0x1B],
    "Enter": [0x1C], "ControlLeft": [0x1D],
    "KeyA": [0x1E], "KeyS": [0x1F], "KeyD": [0x20], "KeyF": [0x21],
    "KeyG": [0x22], "KeyH": [0x23], "KeyJ": [0x24], "KeyK": [0x25],
    "KeyL": [0x26], "Semicolon": [0x27], "Quote": [0x28], "Backquote": [0x29],
    "ShiftLeft": [0x2A], "Backslash": [0x2B],
    "KeyZ": [0x2C], "KeyX": [0x2D], "KeyC": [0x2E], "KeyV": [0x2F],
    "KeyB": [0x30], "KeyN": [0x31], "KeyM": [0x32],
    "Comma": [0x33], "Period": [0x34], "Slash": [0x35],
    "ShiftRight": [0x36], "AltLeft": [0x38], "Space": [0x39],
    "CapsLock": [0x3A], "F1": [0x3B],
    "ArrowUp": [0xE0, 0x48],
    "ArrowDown": [0xE0, 0x50],
    "ArrowLeft": [0xE0, 0x4B],
    "ArrowRight": [0xE0, 0x4D],
    "Home": [0xE0, 0x47],
    "End": [0xE0, 0x4F],
    "Delete": [0xE0, 0x53],
}

FALLBACK_CHAR = {
    "\n": [0x1C], "\r": [0x1C], "\b": [0x0E], " ": [0x39],
    "1": [0x02], "2": [0x03], "3": [0x04], "4": [0x05], "5": [0x06],
    "6": [0x07], "7": [0x08], "8": [0x09], "9": [0x0A], "0": [0x0B],
    "-": [0x0C], "=": [0x0D],
    "q": [0x10], "w": [0x11], "e": [0x12], "r": [0x13], "t": [0x14],
    "y": [0x15], "u": [0x16], "i": [0x17], "o": [0x18], "p": [0x19],
    "a": [0x1E], "s": [0x1F], "d": [0x20], "f": [0x21], "g": [0x22],
    "h": [0x23], "j": [0x24], "k": [0x25], "l": [0x26],
    "z": [0x2C], "x": [0x2D], "c": [0x2E], "v": [0x2F], "b": [0x30],
    "n": [0x31], "m": [0x32],
}


class Machine:
    def __init__(self) -> None:
        self.lock = threading.Lock()
        self.uc: Uc | None = None
        self.running = False
        self.thread: threading.Thread | None = None
        self.cmos_addr = 0
        self.seconds = 0
        self.start_mono = time.time()
        self.status = "off"
        self.eip = 0
        self.ins = 0
        self.mouse_seq = 0
        self._reset_ps2()

    def _reset_ps2(self) -> None:
        """IBM 8042 + PS/2 auxiliary (mouse) device."""
        self.obuf: list[tuple[int, bool]] = []
        self.cmd_byte = 0x65  # IRQ1, system flag, aux clock off, translation
        self.expect: str | None = None
        self.aux_on = False
        self.mouse_stream = False
        self.mx = 160
        self.my = 100
        self.mbtn = 0

    def _put(self, val: int, aux: bool = False) -> None:
        if len(self.obuf) >= 128:
            if aux:
                return
            self.obuf = [item for item in self.obuf if not item[1]]
        self.obuf.append((val & 0xFF, bool(aux)))

    def _status64(self) -> int:
        st = 0
        if self.obuf:
            st |= 0x01
            if self.obuf[0][1]:
                st |= 0x20
        return st

    def _handle_aux_cmd(self, value: int) -> None:
        value &= 0xFF
        if value == 0xFF:
            self.mouse_stream = False
            self.mx, self.my, self.mbtn = 160, 100, 0
            self._put(0xFA, True)
            self._put(0xAA, True)
            self._put(0x00, True)
        elif value == 0xF4:
            self.mouse_stream = True
            self.mx, self.my = 160, 100
            self._put(0xFA, True)
        elif value == 0xF5:
            self.mouse_stream = False
            self._put(0xFA, True)
        elif value == 0xF6:
            self.mouse_stream = False
            self.mx, self.my, self.mbtn = 160, 100, 0
            self._put(0xFA, True)
        else:
            self._put(0xFA, True)

    def _queue_ps2(self, x: int, y: int, buttons: int) -> None:
        if not self.aux_on or not self.mouse_stream:
            return
        dx = x - self.mx
        dy = self.my - y  # PS/2 Y is up-positive
        self.mx = x
        self.my = y
        self.mbtn = buttons
        while True:
            sx = max(-255, min(255, dx))
            sy = max(-255, min(255, dy))
            b0 = 0x08 | (buttons & 7)
            if sx < 0:
                b0 |= 0x10
            if sy < 0:
                b0 |= 0x20
            self._put(b0, True)
            self._put(sx & 0xFF, True)
            self._put(sy & 0xFF, True)
            dx -= sx
            dy -= sy
            if dx == 0 and dy == 0:
                break

    def load_image(self) -> bytes:
        grub = open(os.path.join(BUILD, "grub.bin"), "rb").read()
        kbin = open(os.path.join(BUILD, "proton.bin"), "rb").read()
        if len(grub) > BOOT_PAD:
            raise RuntimeError("GRUB loader too large")
        grub = grub + b"\x00" * (BOOT_PAD - len(grub))
        grub = bytearray(grub)
        struct.pack_into("<I", grub, 0x3FF4, len(kbin))
        return bytes(grub) + kbin

    def hook_in(self, uc: Uc, port: int, size: int, data) -> int:
        if port == 0x64:
            return self._status64()
        if port == 0x60:
            if self.obuf:
                return self.obuf.pop(0)[0]
            return 0
        if port == 0x71:
            if self.cmos_addr == 0x00:
                return int(time.time() - self.start_mono) % 60
            if self.cmos_addr == 0x0A:
                return 0
            if self.cmos_addr == 0x0B:
                return 0x04
            if self.cmos_addr == 0x32:
                return 20
            return 0
        if port == 0x92:
            return 0x02
        return 0

    def hook_out(self, uc: Uc, port: int, size: int, value: int, data) -> None:
        if port == 0x70:
            self.cmos_addr = value & 0x7F
            return
        if port == 0x64:
            cmd = value & 0xFF
            if cmd == 0x20:
                self._put(self.cmd_byte, False)
            elif cmd == 0x60:
                self.expect = "ccb"
            elif cmd == 0xD4:
                self.expect = "aux"
            elif cmd == 0xA8:
                self.aux_on = True
                self.cmd_byte &= ~0x20
            elif cmd == 0xA7:
                self.aux_on = False
                self.cmd_byte |= 0x20
            elif cmd == 0xA9:
                self._put(0x00, False)
            elif cmd == 0xAA:
                self._put(0x55, False)
            elif cmd == 0xAB:
                self._put(0x00, False)
            elif cmd == 0xAE:
                self.cmd_byte &= ~0x10
            elif cmd == 0xAD:
                self.cmd_byte |= 0x10
            return
        if port == 0x60:
            if self.expect == "ccb":
                self.cmd_byte = value & 0xFF
                self.expect = None
                self.aux_on = (self.cmd_byte & 0x20) == 0
            elif self.expect == "aux":
                self.expect = None
                self._handle_aux_cmd(value)

    def hook_unmapped(self, uc, access, addr, size, value, data) -> bool:
        return False

    def boot(self) -> None:
        image = self.load_image()
        uc16 = Uc(UC_ARCH_X86, UC_MODE_16)
        uc16.mem_map(0, MEM_SIZE)
        uc16.mem_write(0x7C00, image)
        uc16.mem_write(VGA, b"\x00" * 80 * 25 * 2)
        uc16.reg_write(UC_X86_REG_CS, 0)
        uc16.reg_write(UC_X86_REG_DS, 0)
        uc16.reg_write(UC_X86_REG_ES, 0)
        uc16.reg_write(UC_X86_REG_SS, 0)
        uc16.reg_write(UC_X86_REG_SP, 0x7C00)
        uc16.reg_write(UC_X86_REG_IP, 0x7C00)
        uc16.reg_write(UC_X86_REG_EDX, 0x00E0)
        uc16.hook_add(UC_HOOK_INSN, self.hook_in, None, 1, 0, UC_X86_INS_IN)
        uc16.hook_add(UC_HOOK_INSN, self.hook_out, None, 1, 0, UC_X86_INS_OUT)

        def skip_e820(uc: Uc, addr: int, size: int, data):
            if addr == 0x7C4C:
                fl = uc.reg_read(UC_X86_REG_EFLAGS)
                uc.reg_write(UC_X86_REG_EFLAGS, fl | 1)
                uc.reg_write(UC_X86_REG_IP, 0x7C4E)

        uc16.hook_add(UC_HOOK_CODE, skip_e820)
        uc16.emu_start(0x7C00, 0x7C86, timeout=2_000_000, count=200_000)
        mem = bytes(uc16.mem_read(0, MEM_SIZE))

        uc = Uc(UC_ARCH_X86, UC_MODE_32)
        uc.mem_map(0, MEM_SIZE)
        uc.mem_write(0, mem)
        uc.reg_write(UC_X86_REG_EAX, uc16.reg_read(UC_X86_REG_EAX))
        uc.reg_write(UC_X86_REG_EBX, uc16.reg_read(UC_X86_REG_EBX))
        uc.reg_write(UC_X86_REG_ECX, uc16.reg_read(UC_X86_REG_ECX))
        uc.reg_write(UC_X86_REG_EDX, uc16.reg_read(UC_X86_REG_EDX))
        uc.reg_write(UC_X86_REG_ESI, uc16.reg_read(UC_X86_REG_ESI))
        uc.reg_write(UC_X86_REG_EDI, uc16.reg_read(UC_X86_REG_EDI))
        uc.reg_write(UC_X86_REG_EBP, 0)
        uc.reg_write(UC_X86_REG_ESP, 0x64010)
        uc.hook_add(UC_HOOK_INSN, self.hook_in, None, 1, 0, UC_X86_INS_IN)
        uc.hook_add(UC_HOOK_INSN, self.hook_out, None, 1, 0, UC_X86_INS_OUT)
        uc.hook_add(UC_HOOK_MEM_UNMAPPED, self.hook_unmapped)

        def on_code(uc: Uc, addr: int, size: int, data):
            self.ins += 1
            if bytes(uc.mem_read(addr, 1)) == b"\xF4":
                uc.reg_write(UC_X86_REG_EIP, addr + 1)

        uc.hook_add(UC_HOOK_CODE, on_code)
        self.uc = uc
        self.eip = 0x7C99
        self.status = "grub"
        self.start_mono = time.time()
        self._reset_ps2()
        self.ins = 0

    def step(self, count: int = 25000) -> None:
        if not self.uc:
            return
        try:
            self.uc.emu_start(self.eip, 0, timeout=0, count=count)
        except UcError:
            pass
        self.eip = self.uc.reg_read(UC_X86_REG_EIP)
        if self.eip >= 0x100000:
            self.status = "kernel"

    def loop(self) -> None:
        while self.running:
            with self.lock:
                self.step()
            time.sleep(0.004)

    def start(self) -> None:
        self.stop()
        with self.lock:
            self.boot()
            self.running = True
        self.thread = threading.Thread(target=self.loop, daemon=True)
        self.thread.start()

    def stop(self) -> None:
        self.running = False
        if self.thread:
            self.thread.join(timeout=1)
            self.thread = None

    def reset(self) -> None:
        self.start()

    def push_key(self, code: str, key: str, shift: bool) -> None:
        scs = KEYMAP.get(code)
        if not scs and key:
            scs = FALLBACK_CHAR.get(key.lower())
        if not scs:
            return
        with self.lock:
            if shift and code not in ("ShiftLeft", "ShiftRight"):
                self._put(0x2A, False)
            for sc in scs:
                self._put(sc, False)

    def type_text(self, text: str) -> None:
        for ch in text:
            if ch == "\n":
                scs = [0x1C]
            else:
                scs = FALLBACK_CHAR.get(ch.lower())
            if scs:
                with self.lock:
                    for sc in scs:
                        self._put(sc, False)

    def push_mouse(self, x: int, y: int, buttons: int) -> None:
        if not self.uc:
            return
        x = max(0, min(319, int(x)))
        y = max(0, min(199, int(y)))
        buttons = int(buttons) & 7
        self.mouse_seq = (self.mouse_seq + 1) & 0xFF
        blob = struct.pack("<HHBB", x, y, buttons, self.mouse_seq)
        with self.lock:
            self.uc.mem_write(VMOUSE, blob)
            if x != self.mx or y != self.my or buttons != self.mbtn:
                self._queue_ps2(x, y, buttons)

    def frame(self) -> dict:
        if not self.uc:
            return {"ready": False, "mode": 3, "status": self.status, "cells": "", "attr": ""}
        mode = struct.unpack("<I", bytes(self.uc.mem_read(VMODE, 4)))[0]
        if mode == 0x13:
            pix = bytes(self.uc.mem_read(GFX, 320 * 200))
            pal = bytes(self.uc.mem_read(VPAL, 256 * 3))
            return {
                "ready": True,
                "mode": 13,
                "status": "gui",
                "eip": self.eip,
                "ins": self.ins,
                "w": 320,
                "h": 200,
                "pixels": base64.b64encode(pix).decode("ascii"),
                "pal": base64.b64encode(pal).decode("ascii"),
            }
        raw = bytes(self.uc.mem_read(VGA, 80 * 25 * 2))
        cp437 = {
            179: "│", 186: "║", 191: "┐", 192: "└", 196: "─",
            217: "┘", 218: "┌", 219: "█",
            187: "╗", 188: "╝", 200: "╚", 201: "╔", 205: "═",
        }
        chars = []
        attrs = []
        for i in range(0, len(raw), 2):
            ch = raw[i]
            if 32 <= ch < 127:
                chars.append(chr(ch))
            elif ch in cp437:
                chars.append(cp437[ch])
            else:
                chars.append(" ")
            attrs.append(raw[i + 1])
        return {
            "ready": True,
            "mode": 3,
            "status": self.status,
            "eip": self.eip,
            "ins": self.ins,
            "cells": "".join(chars),
            "attr": bytes(attrs).hex(),
        }


MACHINE = Machine()


class Handler(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=WEB, **kwargs)

    def log_message(self, fmt, *args):
        if args and str(args[0]).startswith("GET /api/vga"):
            return
        super().log_message(fmt, *args)

    def _json(self, obj, code=200):
        data = json.dumps(obj).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        path = urlparse(self.path).path
        if path == "/api/vga":
            self._json(MACHINE.frame())
            return
        if path == "/api/status":
            self._json({"status": MACHINE.status, "eip": MACHINE.eip, "ins": MACHINE.ins})
            return
        return super().do_GET()

    def do_POST(self):
        path = urlparse(self.path).path
        length = int(self.headers.get("Content-Length", "0") or 0)
        body = self.rfile.read(length) if length else b"{}"
        try:
            payload = json.loads(body.decode("utf-8") or "{}")
        except json.JSONDecodeError:
            payload = {}
        if path == "/api/key":
            MACHINE.push_key(payload.get("code", ""), payload.get("key", ""), bool(payload.get("shift")))
            self._json({"ok": True})
            return
        if path == "/api/reset":
            MACHINE.reset()
            self._json({"ok": True})
            return
        if path == "/api/mouse":
            MACHINE.push_mouse(payload.get("x", 0), payload.get("y", 0), int(payload.get("buttons", 0)))
            self._json({"ok": True})
            return
        if path == "/api/type":
            MACHINE.type_text(str(payload.get("text", "")))
            self._json({"ok": True})
            return
        self._json({"error": "not found"}, 404)


def main() -> int:
    if not os.path.isfile(os.path.join(BUILD, "proton.bin")):
        print("build/proton.bin missing — run make first", file=sys.stderr)
        return 1
    iso = os.path.join(BUILD, "proton.iso")
    if os.path.isfile(iso):
        import shutil
        shutil.copyfile(iso, os.path.join(WEB, "proton.iso"))
    MACHINE.start()
    host, port = "0.0.0.0", int(os.environ.get("PORT", "8080"))
    httpd = ThreadingHTTPServer((host, port), Handler)
    print(f"PROTON live VGA on http://{host}:{port}  (real proton.bin @ 0xB8000)")
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        pass
    MACHINE.stop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
