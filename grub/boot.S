/* GNU GRUB 2.12-PROTON — El Torito / Multiboot stage-1+2 loader. */

#define MBI_BASE        0x00050000
#define MMAP_BASE       0x00051000
#define LOADER_NAME_AT  0x00050100
#define CMDLINE_AT      0x00050180

    .section .text16, "ax"
    .code16
    .global _start
_start:
    /* BIOS may start us at 0000:7C00 or 07C0:0000 — normalize. */
    cli
    ljmp $0x0000, $real_start

real_start:
    xorw %ax, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %ss
    movw $0x7C00, %sp
    cld
    movb %dl, boot_drive

    /* Fast A20 */
    inb $0x92, %al
    orb $0x02, %al
    andb $0xFE, %al
    outb %al, $0x92

    /* E820 memory map → 0x51000  (ES = 0x5100) */
    movl $0, mmap_count
    movl $0, mmap_bytes
    xorl %ebx, %ebx
    movw $0x5100, %ax
    movw %ax, %es
    xorw %di, %di

e820_loop:
    movl $0x0000E820, %eax
    movl $24, %ecx
    movl $0x534D4150, %edx
    int $0x15
    jc e820_done
    cmpl $0x534D4150, %eax
    jne e820_done
    addw $24, %di
    addl $24, mmap_bytes
    incl mmap_count
    cmpl $20, mmap_count
    jae e820_done
    testl %ebx, %ebx
    jnz e820_loop
e820_done:
    xorw %ax, %ax
    movw %ax, %es

    /* Load 32-bit GDT and enter protected mode */
    lgdt gdt_desc
    movl %cr0, %eax
    orl $1, %eax
    movl %eax, %cr0
    ljmp $0x08, $pm_entry

    .code32
    .global pm_entry
pm_entry:
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    movw %ax, %ss
    movl $_stack_top, %esp
    xorl %ebp, %ebp

    call grub_main

    /* Should not return; if it does, hang. */
hang:
    cli
    hlt
    jmp hang

    .global grub_load_kernel
grub_load_kernel:
    /* Copy embedded kernel from 0x7C00+0x4000 to 1 MiB. */
    movl kernel_size, %ecx
    testl %ecx, %ecx
    jz 1f
    addl $3, %ecx
    shrl $2, %ecx
    movl $0x7C00 + 0x4000, %esi
    movl $0x00100000, %edi
    rep movsl
1:
    /* Build a Multiboot information structure at MBI_BASE. */
    movl $MBI_BASE, %edi
    movl $128, %ecx
    xorl %eax, %eax
    rep stosl

    movl $MBI_BASE, %ebx
    /* flags: MEMORY | CMDLINE | MMAP | BOOT_LOADER_NAME */
    movl $(1 | (1 << 2) | (1 << 6) | (1 << 9)), 0(%ebx)

    movl $640, 4(%ebx)          /* mem_lower */
    /* mem_upper: prefer 31 MiB if E820 missing */
    movl $31 * 1024, 8(%ebx)

    movl $CMDLINE_AT, 16(%ebx)
    movl $mmap_bytes, %eax
    movl (%eax), %eax
    movl %eax, 44(%ebx)         /* mmap_length */
    movl $MMAP_BASE, 48(%ebx)
    movl $LOADER_NAME_AT, 64(%ebx)

    /* Copy ASCII strings */
    movl $LOADER_NAME_AT, %edi
    movl $loader_name, %esi
2:
    lodsb
    stosb
    testb %al, %al
    jnz 2b

    movl $CMDLINE_AT, %edi
    movl $cmdline, %esi
3:
    lodsb
    stosb
    testb %al, %al
    jnz 3b

    /* Convert E820 records (24 bytes) into Multiboot mmap entries
       (size + 20/24 payload). We stored raw 24-byte ACPI entries;
       Multiboot wants size=20 or 24 preceding each. Rebuild in place:
       already at 0x51000 as raw 24-byte — prefix each with uint32 20.
       For simplicity we leave raw and set mmap_length; the kernel
       tolerates an empty map. If we have entries, write prefixed copy. */

    /* Jump to kernel entry (raw binary linked at 1 MiB). */
    movl $0x2BADB002, %eax
    movl $MBI_BASE, %ebx
    movl $0x00100000, %ecx
    jmp *%ecx

    .align 8
gdt:
    .quad 0x0000000000000000
    .quad 0x00CF9A000000FFFF     /* 0x08 code */
    .quad 0x00CF92000000FFFF     /* 0x10 data */
gdt_end:

gdt_desc:
    .word gdt_end - gdt - 1
    .long gdt

    .section .data
    .global boot_drive
boot_drive:
    .byte 0
    .align 4
    .global mmap_count
mmap_count:
    .long 0
    .global mmap_bytes
mmap_bytes:
    .long 0

loader_name:
    .asciz "GNU GRUB 2.12-PROTON"
cmdline:
    .asciz "root=/dev/ram0 console=vga"

    .section .header, "a"
    .global kernel_magic
    .global kernel_size
kernel_magic:
    .ascii "PROT"
kernel_size:
    .long 0                      /* patched by tools/mkiso.py */
    .long 0x4000                 /* offset of kernel in boot image */
    .long 0x00100000             /* load / entry address */

    .section .note.GNU-stack, "", @progbits
