.intel_syntax noprefix
.text
.extern scanf
.global add_scanf

add_scanf:
    sub rsp, 8
    mov rsi, rsp

    sub rsp, 8
    mov rdx, rsp

    mov rdi, offset format_str

    push rsi
    push rdx

    push r10
    call scanf
    pop r10

    pop rdx
    pop rsi

    mov rax, qword ptr [rsi]
    add rax, qword ptr [rdx]

    add rsp, 16

    ret

.data
    format_str:
     .string "%lld %lld"
