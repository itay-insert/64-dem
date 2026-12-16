BITS 64

extern APIC_base
extern exception_handler
extern timer_handler

global spurious_stub
global isr_eoi
global exception_stub_table
global timer_stub

global save_rax
global save_rbx
global save_rcx
global save_rdx
global save_rbp
global save_rdi
global save_rsi
global save_r8
global save_r9
global save_r10
global save_r11
global save_r12
global save_r13
global save_r14
global save_r15

global save_registers
global restore_registers

extern former_ss
extern former_cs
extern former_rflags
extern former_rsp
extern former_rip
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

save_rax dq 0
save_rbx dq 0
save_rcx dq 0
save_rdx dq 0
save_rbp dq 0
save_rdi dq 0
save_rsi dq 0
save_r8 dq 0
save_r9 dq 0
save_r10 dq 0
save_r11 dq 0
save_r12 dq 0
save_r13 dq 0
save_r14 dq 0
save_r15 dq 0

save_registers:
    mov qword [rel save_rax], rax
    mov qword [rel save_rbx], rbx 
    mov qword [rel save_rcx], rcx
    mov qword [rel save_rdx], rdx
    mov qword [rel save_rbp], rbp
    mov qword [rel save_rdi], rdi
    mov qword [rel save_rsi], rsi
    mov qword [rel save_r8], r8
    mov qword [rel save_r9], r9
    mov qword [rel save_r10], r10
    mov qword [rel save_r11], r11
    mov qword [rel save_r12], r12
    mov qword [rel save_r13], r13
    mov qword [rel save_r14], r14
    mov qword [rel save_r15], r15
    ret

restore_registers:
    mov rax, qword [rel save_rax]
    mov rbx, qword [rel save_rbx]
    mov rcx, qword [rel save_rcx]
    mov rdx, qword [rel save_rdx]
    mov rbp, qword [rel save_rbp]
    mov rdi, qword [rel save_rdi]
    mov rsi, qword [rel save_rsi]
    mov r8, qword [rel save_r8]
    mov r9, qword [rel save_r9]
    mov r10, qword [rel save_r10]
    mov r11, qword [rel save_r11]
    mov r12, qword [rel save_r12]
    mov r13, qword [rel save_r13]
    mov r14, qword [rel save_r14]
    mov r15, qword [rel save_r15]
    ret

isr_timer:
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
mov rax, [rbp + 120 + 512]
mov rdi, [rax + 8] ; interrupted CS
mov rsi, [rax]     ; interrupted RIP
call timer_handler
mov rsp, rbp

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
iretq

isr_spurious:
    SAVE_HANDLER_STATE
    RESTORE_HANDLER_STATE 0
    mov rsp, [rsp + 512]
    iretq

; Timer work is safe when interrupted at this explicit kernel idle point.
global interrupt_idle
global interrupt_idle_resume
interrupt_idle:
    sti
    hlt
interrupt_idle_resume:
    ret

isr_eoi:
    SAVE_HANDLER_STATE
    push rax
    mov rax, [rel APIC_base]
    add rax, 0xb0
    mov dword [rax], 0
    RESTORE_HANDLER_STATE 8
    pop rax
    mov rsp, [rsp + 512]
    iretq

; Exceptions without a hardware error code get a synthetic zero.  Every stub
; therefore enters common_exception with [rsp] = vector and [rsp+8] = error.
%macro ISR_NO_ERROR 1
global exception_stub_%1
exception_stub_%1:
    push qword 0
    push qword %1
    jmp common_exception
%endmacro

%macro ISR_ERROR 1
global exception_stub_%1
exception_stub_%1:
    push qword %1
    jmp common_exception
%endmacro

ISR_NO_ERROR 0
ISR_NO_ERROR 1
ISR_NO_ERROR 2
ISR_NO_ERROR 3
ISR_NO_ERROR 4
ISR_NO_ERROR 5
ISR_NO_ERROR 6
ISR_NO_ERROR 7
ISR_ERROR    8
ISR_NO_ERROR 9
ISR_ERROR    10
ISR_ERROR    11
ISR_ERROR    12
ISR_ERROR    13
ISR_ERROR    14
ISR_NO_ERROR 15
ISR_NO_ERROR 16
ISR_ERROR    17
ISR_NO_ERROR 18
ISR_NO_ERROR 19
ISR_NO_ERROR 20
ISR_ERROR    21
ISR_NO_ERROR 22
ISR_NO_ERROR 23
ISR_NO_ERROR 24
ISR_NO_ERROR 25
ISR_NO_ERROR 26
ISR_NO_ERROR 27
ISR_NO_ERROR 28
ISR_ERROR    29
ISR_ERROR    30
ISR_NO_ERROR 31

common_exception:
    cli
    SAVE_HANDLER_STATE

    ; Preserve the interrupted integer state before diagnostics clobber it.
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
    mov rax, [rsp + 120 + 512] ; normalized exception frame
    mov rdi, [rax]             ; vector
    mov rsi, [rax + 8]         ; error code
    mov rdx, [rax + 16]        ; saved RIP
    mov rcx, [rax + 24]        ; saved CS
    mov r8,  [rax + 32]        ; saved RFLAGS
    mov r9, cr2                ; meaningful for #PF, harmless otherwise
    mov r10, [rax + 40]        ; saved RSP (the faulting context)

    and rsp, -16
    sub rsp, 16               ; stack argument and call-site alignment
    mov [rsp], r10
    call exception_handler

.halt:
    hlt
    jmp .halt

exception_beep:
   
    mov al, 0xb6
    out 0x43, al

   
    mov ax, 1356
    out 0x42, al
    mov al, ah
    out 0x42, al

   
    in al, 0x61
    mov ah, al
    or al, 0x03
    out 0x61, al

    
    mov ecx, 10000000
.delay:
    pause
    loop .delay

   
    out 0x61, al
    ret

section .rodata
align 8
exception_stub_table:
%assign i 0
%rep 32
    ; Store a link/load-address-independent signed offset.  idt.c adds the
    ; runtime address of this table before installing the gate.
    dq exception_stub_%+i - exception_stub_table
%assign i i+1
%endrep

section .rodata
align 8
spurious_stub:
dq isr_spurious - spurious_stub

section .rodata
align 8
timer_stub:
dq isr_timer - timer_stub


extern keyboard_handler

global isr_keyboard
global keyboard_stub

section .text

isr_keyboard:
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

    ; Preserve the saved-register stack position.
    ; Align RSP for the System V AMD64 C calling convention.
    mov rbp, rsp
    and rsp, -16
    call keyboard_handler
    mov rsp, rbp

    ; Acknowledge the interrupt at the Local APIC.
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

section .rodata
align 8

keyboard_stub:
    dq isr_keyboard - keyboard_stub

; Device vectors 0x50..0x7f. No error code is pushed for external IRQs.
extern device_irq_dispatch
global device_irq_stub_table
section .text
%assign irq_vector 0x50
%rep 48
device_irq_%+irq_vector:
    push qword irq_vector
    jmp device_irq_common
%assign irq_vector irq_vector+1
%endrep

device_irq_common:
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
    mov rax, [rsp + 120 + 512]
    mov rdi, [rax]
    mov rbp, rsp
    and rsp, -16
    call device_irq_dispatch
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
    add rsp, 8
    iretq

section .rodata
align 8
device_irq_stub_table:
%assign irq_vector 0x50
%rep 48
    dq device_irq_%+irq_vector - device_irq_stub_table
%assign irq_vector irq_vector+1
%endrep
