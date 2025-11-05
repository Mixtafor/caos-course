    .intel_syntax noprefix

    .text
    .global dot_product

dot_product:
    xorps xmm0, xmm0
    xorps xmm1, xmm1
    xorps xmm2, xmm2
    vxorps ymm6, ymm6, ymm6 #result

.loop:

    cmp rdi, 8
    jb .less8

    sub rdi, 8
    vmovups ymm4, ymmword ptr [rsi]
    vmovups ymm5, ymmword ptr [rdx]
    add rsi, 32
    add rdx, 32

    vmulps ymm4, ymm4, ymm5

    vaddps ymm6, ymm6, ymm4

    jmp .loop

.less8:
    cmp rdi, 0
    je .ret

    movss xmm1, dword ptr [rsi]
    movss xmm2, dword ptr [rdx]

    add rsi, 4
    add rdx, 4

    mulss xmm1, xmm2
    addss xmm0, xmm1

    dec rdi
    jmp .less8


.ret:
    sub rsp, 32
    vmovups ymmword ptr [rsp], ymm6

    addss xmm0, dword ptr [rsp]
    add rsp, 4
    addss xmm0, dword ptr [rsp]
    add rsp, 4
    addss xmm0, dword ptr [rsp]
    add rsp, 4
    addss xmm0, dword ptr [rsp]
    add rsp, 4
    addss xmm0, dword ptr [rsp]
    add rsp, 4
    addss xmm0, dword ptr [rsp]
    add rsp, 4
    addss xmm0, dword ptr [rsp]
    add rsp, 4
    addss xmm0, dword ptr [rsp]
    add rsp, 4

    ret
