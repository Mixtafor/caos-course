  .intel_syntax noprefix

  .text
  .global my_memcpy

my_memcpy:

    mov rax, rdx
    xor rdx, rdx
    mov rcx, 8
    idiv rcx
    mov r8, rdi

.loop8:
    cmp rax, 0
    je .loop1

    mov r11, qword ptr [rsi]
    mov qword ptr [rdi], r11
    add rsi, 8
    add rdi, 8

    dec rax
    jmp .loop8

.loop1:
    cmp rdx, 0
    je .ret


    mov r11b, byte ptr [rsi]
    mov byte ptr [rdi], r11b
    inc rsi
    inc rdi

    dec rdx
    jmp .loop1

.ret:
  mov rax, r8
  ret


