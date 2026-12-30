; Luaz Win64 Full FFI ABI Trampoline (Microsoft x64 Calling Convention)
; Copyright (c) 2026 MidasRX / Zerdium LLC (ZEC-1.0 License)
;
; uint64_t luaz_ffi_call_win64(
;     void           *fn,       ; RCX
;     const uint64_t *slots,    ; RDX (array of 12 uint64_t slots)
;     int             argc,     ; R8D (unused beyond validation; slots[0..11] always valid)
;     uint64_t       *out_xmm0  ; R9  (optional pointer receiving raw 64-bit XMM0 return)
; );

.code

PUBLIC luaz_ffi_call_win64
luaz_ffi_call_win64 PROC FRAME
    push rbp
    .pushreg rbp
    push rbx
    .pushreg rbx
    push rsi
    .pushreg rsi
    sub rsp, 96                 ; 32B shadow space + 64B stack args (args 5..12); RSP now 16-byte aligned
    .allocstack 96
    .endprolog

    mov rbx, rcx                ; target function pointer
    mov r10, rdx                ; slots[0..11]
    mov rsi, r9                 ; out_xmm0 pointer

    ; Copy stack arguments slots[4..11] -> [rsp+20h .. rsp+58h]
    mov rax, qword ptr [r10 + 32]
    mov qword ptr [rsp + 32], rax
    mov rax, qword ptr [r10 + 40]
    mov qword ptr [rsp + 40], rax
    mov rax, qword ptr [r10 + 48]
    mov qword ptr [rsp + 48], rax
    mov rax, qword ptr [r10 + 56]
    mov qword ptr [rsp + 56], rax
    mov rax, qword ptr [r10 + 64]
    mov qword ptr [rsp + 64], rax
    mov rax, qword ptr [r10 + 72]
    mov qword ptr [rsp + 72], rax
    mov rax, qword ptr [r10 + 80]
    mov qword ptr [rsp + 80], rax
    mov rax, qword ptr [r10 + 88]
    mov qword ptr [rsp + 88], rax

    ; Load first 4 arguments into BOTH XMM0..XMM3 (f32/f64) and RCX/RDX/R8/R9 (int/ptr)
    movq xmm0, qword ptr [r10 + 0]
    movq xmm1, qword ptr [r10 + 8]
    movq xmm2, qword ptr [r10 + 16]
    movq xmm3, qword ptr [r10 + 24]

    mov rcx, qword ptr [r10 + 0]
    mov rdx, qword ptr [r10 + 8]
    mov r8,  qword ptr [r10 + 16]
    mov r9,  qword ptr [r10 + 24]

    call rbx

    test rsi, rsi
    jz done_ret
    movq qword ptr [rsi], xmm0

done_ret:
    add rsp, 96
    pop rsi
    pop rbx
    pop rbp
    ret
luaz_ffi_call_win64 ENDP

; int luaz_win64_setjmp(void *buf /* RCX, >= 256 bytes */)
PUBLIC luaz_win64_setjmp
luaz_win64_setjmp PROC
    mov qword ptr [rcx + 0],   rbx
    mov qword ptr [rcx + 8],   rbp
    mov qword ptr [rcx + 16],  rdi
    mov qword ptr [rcx + 24],  rsi
    mov qword ptr [rcx + 32],  r12
    mov qword ptr [rcx + 40],  r13
    mov qword ptr [rcx + 48],  r14
    mov qword ptr [rcx + 56],  r15
    lea rax, [rsp + 8]
    mov qword ptr [rcx + 64],  rax
    mov rax, qword ptr [rsp]
    mov qword ptr [rcx + 72],  rax
    stmxcsr dword ptr [rcx + 80]
    movdqu xmmword ptr [rcx + 96],  xmm6
    movdqu xmmword ptr [rcx + 112], xmm7
    movdqu xmmword ptr [rcx + 128], xmm8
    movdqu xmmword ptr [rcx + 144], xmm9
    movdqu xmmword ptr [rcx + 160], xmm10
    movdqu xmmword ptr [rcx + 176], xmm11
    movdqu xmmword ptr [rcx + 192], xmm12
    movdqu xmmword ptr [rcx + 208], xmm13
    movdqu xmmword ptr [rcx + 224], xmm14
    movdqu xmmword ptr [rcx + 240], xmm15
    xor eax, eax
    ret
luaz_win64_setjmp ENDP

; void __declspec(noreturn) luaz_win64_longjmp(void *buf /* RCX */, int val /* EDX */)
PUBLIC luaz_win64_longjmp
luaz_win64_longjmp PROC
    mov rbx, qword ptr [rcx + 0]
    mov rbp, qword ptr [rcx + 8]
    mov rdi, qword ptr [rcx + 16]
    mov rsi, qword ptr [rcx + 24]
    mov r12, qword ptr [rcx + 32]
    mov r13, qword ptr [rcx + 40]
    mov r14, qword ptr [rcx + 48]
    mov r15, qword ptr [rcx + 56]
    ldmxcsr dword ptr [rcx + 80]
    movdqu xmm6,  xmmword ptr [rcx + 96]
    movdqu xmm7,  xmmword ptr [rcx + 112]
    movdqu xmm8,  xmmword ptr [rcx + 128]
    movdqu xmm9,  xmmword ptr [rcx + 144]
    movdqu xmm10, xmmword ptr [rcx + 160]
    movdqu xmm11, xmmword ptr [rcx + 176]
    movdqu xmm12, xmmword ptr [rcx + 192]
    movdqu xmm13, xmmword ptr [rcx + 208]
    movdqu xmm14, xmmword ptr [rcx + 224]
    movdqu xmm15, xmmword ptr [rcx + 240]
    mov eax, edx
    test eax, eax
    jnz nonzero_val
    mov eax, 1
nonzero_val:
    mov rdx, qword ptr [rcx + 72]
    mov rsp, qword ptr [rcx + 64]
    jmp rdx
luaz_win64_longjmp ENDP

END

