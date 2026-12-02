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

END
