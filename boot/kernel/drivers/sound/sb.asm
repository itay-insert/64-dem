BITS 64

extern APIC_base
extern SB_handler
extern sse_support

; Reserve an aligned FXSAVE area without changing the interrupted registers.
; The original stack pointer follows the 512-byte area.
%macro SAVE_HANDLER_STATE 0
    sub rsp, 528
    mov [rsp], rax
    lea rax, [rsp + 528]
    and rsp, -16
    mov [rsp + 512], rax
    mov rax, [rax - 528]
    cmp byte [rel sse_support], 1
    jne %%done
    fxsave64 [rsp]
%%done:
%endmacro

; The argument is the size of the general-purpose register frame.
%macro RESTORE_HANDLER_STATE 1
    cmp byte [rel sse_support], 1
    jne %%done
    fxrstor64 [rsp + %1]
%%done:
%endmacro
global get_irq_addr

extern former_cs
extern former_rflags
extern former_rip
extern former_rsp
extern former_ss


get_irq_addr:
lea rax, [rel sb_irq]
ret


sb_irq:
    SAVE_HANDLER_STATE
    push rax
    push rbx
    push rcx
    push rdx
    push rbp
    push rdi
    push rsi
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    cld
    mov rbp, rsp
    and rsp, -16
    call SB_handler
    mov rsp, rbp

    mov rax, [rel APIC_base]
    mov dword [rax + 0xB0], 0

    RESTORE_HANDLER_STATE 120
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rsi
    pop rdi
    pop rbp
    pop rdx
    pop rcx
    pop rbx
    pop rax
    mov rsp, [rsp + 512]

    push rdi
    push rsi
    push rdx
    push rcx
    push r8
    mov rdi, [rsp + 40] ; rip 
    mov rsi, [rsp + 48] ; cs
    mov rdx, [rsp + 56] ; rflags
    mov rcx, [rsp + 64] ; rsp
    mov r8, [rsp + 72] ; ss

    mov qword [rel former_ss], r8
    mov qword [rel former_cs], rsi
    mov qword [rel former_rflags], rdx
    mov qword [rel former_rsp], rcx
    mov qword [rel former_rip], rdi

    pop r8
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    iretq
