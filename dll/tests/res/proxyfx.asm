; proxy_forward_test's caller: one call with every argument register, xmm0-3 and four stack arguments set (FxArgs in
; proxyfx.h). It has unwind data, so an access violation inside the call can be caught.
option casemap:none
.code

; void FxCall(void* fn, FxArgs* args)
public FxCall
FxCall proc frame
    push rbx
    .pushreg rbx
    sub  rsp, 64
    .allocstack 64
    .endprolog
    mov  rbx, rdx
    mov  rax, rcx
    mov  r10, [rbx+96]
    mov  [rsp+32], r10
    mov  r10, [rbx+104]
    mov  [rsp+40], r10
    mov  r10, [rbx+112]
    mov  [rsp+48], r10
    mov  r10, [rbx+120]
    mov  [rsp+56], r10
    movups xmm0, [rbx+32]
    movups xmm1, [rbx+48]
    movups xmm2, [rbx+64]
    movups xmm3, [rbx+80]
    mov  rcx, [rbx]
    mov  rdx, [rbx+8]
    mov  r8,  [rbx+16]
    mov  r9,  [rbx+24]
    call rax
    mov  [rbx+128], rax
    add  rsp, 64
    pop  rbx
    ret
FxCall endp

end
