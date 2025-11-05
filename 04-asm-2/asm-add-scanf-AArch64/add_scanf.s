  .text
  .global add_scanf

  .macro push Xn
    sub sp, sp, 16
    str \Xn, [sp]
  .endm

  .macro pop Xn
    ldr \Xn, [sp]
    add sp, sp, 16
  .endm

add_scanf:
    str x30, [sp, #-16]!
    sub sp, sp, #16

    mov x1, sp
    add x2, sp, #8
    adr x0, scanf_format_string

    bl scanf

    ldr x1, [sp]
    ldr x2, [sp, #8]
    add x0, x1, x2
    add sp, sp, #16

    ldr x30, [sp], #16
    ret

  .section .rodata

scanf_format_string:
  .string "%lld %lld"
