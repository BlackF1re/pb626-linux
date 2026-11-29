/* Preserve the native kernel relocation. The paired SPL can request a
 * separate device tree and RAM filesystem for a cold charger start. */
.syntax unified
.arm
.arch armv7-a
.section .text,"ax"
.global _start
_start:
    cpsid if, #0x13
    mov r5, r0
    mov r6, r1
    bl led_on
    mrc p15, 0, r4, c1, c0, 0
    tst r4, #5
    bne fatal
    bic r4, r4, #0x1800
    mcr p15, 0, r4, c1, c0, 0
    dsb sy
    isb sy
    ldr sp, =0x47ff0000
    mov r0, #0
    ldr r1, =0x01c20c94
    str r0, [r1]
    ldr r0, =kernel_start
    ldr r1, =kernel_end
    ldr r2, =0x46000000
    bl copy_words
    ldr r0, =0x50424348
    cmp r5, r0
    bne normal_dtb
    mvn r0, r0
    cmp r6, r0
    bne normal_dtb
    ldr r0, =charge_dtb_start
    ldr r1, =charge_dtb_end
    cmp r0, r1
    beq normal_dtb
    /* The installer replaces the fixed-size waveform slot. Until then the
     * image can boot normally, including when written without the installer. */
    ldr r2, =waveform_slot
    ldr r2, [r2]
    ldr r3, =0x32364250  /* "PB62" */
    cmp r2, r3
    beq normal_dtb
    ldr r2, =0x47000000
    bl copy_words
    ldr r0, =initrd_start
    ldr r1, =initrd_end
    ldr r2, =0x45000000
    bl copy_words
    b check_image
normal_dtb:
    ldr r0, =dtb_start
    ldr r1, =dtb_end
    ldr r2, =0x47000000
    bl copy_words
check_image:
    dsb sy
    /* Cheap format checks, not a substitute for an integrity check. */
    ldr r0, =0x46000024
    ldr r1, [r0]
    ldr r2, =0x016f2818
    cmp r1, r2
    bne fatal
    ldr r0, =0x47000000
    ldr r1, [r0]
    ldr r2, =0xedfe0dd0
    cmp r1, r2
    bne fatal
    mov r0, #0
    mcr p15, 0, r0, c7, c5, 0
    mcr p15, 0, r0, c7, c5, 6
    dsb sy
    isb sy
    mvn r1, #0
    ldr r2, =0x47000000
    mov lr, #0
    ldr r3, =0x46000000
    bx r3
copy_words:
    cmp r0, r1
    bxhs lr
1:  ldr r3, [r0], #4
    str r3, [r2], #4
    cmp r0, r1
    blo 1b
    bx lr
led_on:
    ldr r0, =0x01c20068
    ldr r1, [r0]
    orr r1, r1, #0x20
    str r1, [r0]
    dsb sy
    ldr r0, =0x01c20894
    ldr r1, [r0, #12]
    bic r1, r1, #0x100
    str r1, [r0, #12]
    ldr r1, [r0]
    bic r1, r1, #0xf
    orr r1, r1, #1
    str r1, [r0]
    dsb sy
    bx lr
fatal:
    bl led_on
    ldr r0, =0x01c208a0
1:  ldr r1, [r0]
    eor r1, r1, #0x100
    str r1, [r0]
    dsb sy
    mov r2, #0x00400000
2:  subs r2, r2, #1
    bne 2b
    b 1b
.ltorg
.balign 4
charge_dtb_start:
    .incbin "charge.dtb"
.balign 4
charge_dtb_end:
initrd_start:
    .incbin "initrd.bin"
.balign 4
initrd_end:
    .include "waveform-slot.inc"
kernel_start:
    .incbin "kernel.bin"
.balign 4
kernel_end:
dtb_start:
    .incbin "board.dtb"
.balign 4
dtb_end:
