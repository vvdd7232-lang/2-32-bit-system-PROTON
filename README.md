# PROTON

**32-битная операционная система с загрузчиком GNU GRUB.**

```
  ####   ####    ###   #####   ###   #   #
  #   #  #   #  #   #    #    #   #  ##  #
  ####   ####   #   #    #    #   #  # # #
  #      #  #   #   #    #    #   #  #  ##
  #      #   #   ###     #     ###   #   #

  PROTON 32-bit System  v1.0.0  "Nucleus"
  Multiboot / GNU GRUB  •  i386 protected mode
```

PROTON — самостоятельное ядро **i386**, которое грузится через **Multiboot 1**.
В ISO встроен загрузчик **GNU GRUB 2.12-PROTON**: синее меню, таймаут,
командная строка `grub>` и передача управления ядру с магией `0x2BADB002`.

## Что внутри

| Слой | Что делает |
| --- | --- |
| **GRUB** (`grub/`) | El Torito, A20, E820, переход в protected mode, меню, CLI, загрузка Multiboot |
| **Ядро** (`src/`) | GDT, IDT, PIC 8259, PIT 100 Гц, PS/2 клавиатура и мышь (8042, IRQ12), куча, ramfs, VGA 80×25 |
| **Шелл** | `help`, `gui`, `cpu`, `mem`, `ls`/`cat`, `snake`, `calc`, `dmesg`, `reboot`… |
| **GUI** | VGA Mode 13h 320×200, курсор, клик, перетаскивание окон (`gui` / `startx`) |
| **ISO** | ISO 9660 + El Torito, файлы `/boot/proton.bin` и `/boot/grub/grub.cfg` |

Цепочка загрузки:

```
BIOS / QEMU
  → El Torito (no-emulation) @ 0000:7C00
    → GNU GRUB 2.12-PROTON  (меню / grub>)
      → Multiboot EAX=0x2BADB002  EBX=mbi
        → PROTON kmain @ 1 MiB
```

Ядро — обычный **ELF32**, его можно грузить и системным GRUB:

```
menuentry "PROTON 32-bit System" {
    multiboot /boot/proton.bin
    boot
}
```

## Сборка

Нужны `gcc` с `-m32`, `ld` (`elf_i386`), `objcopy`, `python3`, `make`.

```bash
make            # ядро + GRUB + build/proton.iso
make verify     # проверка Multiboot / El Torito
make run        # qemu-system-i386 -cdrom build/proton.iso -m 32
make run-kernel # qemu -kernel build/proton.elf  (минуя ISO)
make iso-grub   # ISO через системный grub-mkrescue (если установлен)
```

Артефакты:

- `build/proton.elf` — ELF32 Multiboot-ядро
- `build/proton.bin` — сырой образ, линкованный на `0x00100000`
- `build/grub.bin` — загрузчик GRUB
- `build/proton.iso` — загрузочный CD

## Запуск

```bash
qemu-system-i386 -cdrom build/proton.iso -m 32
```

В меню GRUB: стрелки, Enter, `c` — командная строка.

```
grub> ls
grub> cat
grub> boot
```

В шелле ядра:

```
proton@i386:~# help
proton@i386:~# about
proton@i386:~# cpu
proton@i386:~# mem
proton@i386:~# ls
proton@i386:~# snake
```

## Дерево

```
include/     публичные заголовки ядра
src/         ядро (C + GAS)
grub/        загрузчик GRUB (16/32-bit)
iso/boot/grub/grub.cfg
tools/mkiso.py     ISO 9660 + El Torito
tools/verify.py
web/         живой VGA-сеанс (меню GRUB + шелл)
```

## Лицензия

MIT. См. `LICENSE`.
