; What a resolver's callee is allowed to do to the volatile registers, done to all of them, so a thunk that forgets to
; save one forwards garbage every time instead of when the compiler happens to use it.
option casemap:none
.code

; bool FxTrash() -- true when the caller's stack was aligned
public FxTrash
FxTrash proc
    lea  rax, [rsp+8]
    and  rax, 15
    cmp  rax, 0
    sete al
    movzx eax, al
    mov  rcx, 0DEAD0001DEAD0001h
    mov  rdx, rcx
    mov  r8,  rcx
    mov  r9,  rcx
    mov  r10, rcx
    mov  r11, rcx
    movq xmm0, rcx
    movlhps xmm0, xmm0
    movaps xmm1, xmm0
    movaps xmm2, xmm0
    movaps xmm3, xmm0
    movaps xmm4, xmm0
    movaps xmm5, xmm0
    ; the caller's four home slots are the callee's to write
    mov  [rsp+8],  rcx
    mov  [rsp+16], rcx
    mov  [rsp+24], rcx
    mov  [rsp+32], rcx
    ret
FxTrash endp

end
