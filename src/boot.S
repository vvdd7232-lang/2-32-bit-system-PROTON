/* PROTON kernel entry — Multiboot 1 header for GNU GRUB.
 *
 * _start sits at 0x00100000 so a raw-binary loader can jump there.
 * The Multiboot header follows immediately (still inside the first 8 KiB)
 * and is only *searched* by GRUB, never executed.
 */

#define MULTIBOOT_MAGIC    0x1BADB002
#define MULTIBOOT_FLAGS    0x00000003   /* page-align + memory info */
#define MULTIBOOT_CHECKSUM -(MULTIBOOT_MAGIC + MULTIBOOT_FLAGS)

    .section .text
    .global _start
    .extern kmain
    .type _start, @function
_start:
    jmp real_start

    .align 4
    .long MULTIBOOT_MAGIC
    .long MULTIBOOT_FLAGS
    .long MULTIBOOT_CHECKSUM

real_start:
    cli
    /* GRUB: EAX = magic, EBX = mbi. Keep them out of EAX/ECX/EDI
       because those are used to clear BSS — and the stack lives in BSS. */
    movl %eax, %esi
    movl %ebx, %edx

    movl $_bss_start, %edi
    movl $_bss_end, %ecx
    subl %edi, %ecx
    xorl %eax, %eax
    rep stosb

    movl $stack_top, %esp
    xorl %ebp, %ebp
    pushl %edx
    pushl %esi
    call kmain

.hang:
    cli
    hlt
    jmp .hang

    .size _start, . - _start

    .section .note.GNU-stack, "", @progbits

    .section .bss
    .align 16
    .global stack_bottom
stack_bottom:
    .skip 16384
    .global stack_top
stack_top:
