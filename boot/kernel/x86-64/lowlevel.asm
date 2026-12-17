BITS 64


extern APIC_base
extern IO_APIC

global stack_get
global check_1gb_PageSupport
global reload_cr3
global kernel_trampoline
global load_gdt
global discover_APIC
global load_idt
global disable_pic
global read_msr
global write_msr
global lapic_read
global lapic_write
global ioapic_read
global ioapic_write
global enable_interrupts
global disable_interrupts
global MMIO_read64
global MMIO_write64
global MMIO_read32
global MMIO_write32
global MMIO_read16
global MMIO_write16
global MMIO_read8
global MMIO_write8
global Bsf
global read_tsc
global tsc_freq
global sse_add_support

section .text

stack_get:
mov rax, rsp
add rax, 8
ret



check_1gb_PageSupport:
push rbx

mov eax, 0x80000001
cpuid
test edx,1<<26
setnz al
movzx eax, al

pop rbx
ret

reload_cr3:
mov cr3, rdi
ret

kernel_trampoline:
mov rax, r8
jmp rax


load_gdt:
lgdt [rdi]

push qword 0x08
lea rax, [rel reload]
push rax
retfq

reload:
mov ax, 0x10
mov ds, ax
mov es, ax
mov ss, ax

mov ax, 0x28
ltr ax
ret



discover_APIC:
mov ecx, 0x1B
rdmsr
shl rdx, 32
or rax, rdx
and rax, 0xfffffffffffff000
mov rdx, 0xFFFF900000000000
add rax, rdx
ret

load_idt:
lidt [rdi]
ret


disable_pic:
cli ; disable interrupts in case

mov dx, 0x20 ; remap master

mov al, 0x11 
out dx, al

inc dx

mov al, 0x20
out dx, al

mov al, 0x4
out dx, al

mov al, 0x1
out dx, al


mov dx, 0xA0 ; remap slave

mov al, 0x11
out dx, al

inc dx

mov al, 0x28
out dx, al

mov al, 0x2
out dx, al

mov al, 0x1
out dx, al

mov al, 0xFF ; mask pic
out 0x21, al
out 0xA1, al
ret 


read_msr:
mov ecx, edi
rdmsr
shl rdx, 32
or rax, rdx
ret

write_msr:
mov eax, esi
shr rsi, 32
mov edx, esi
mov ecx, edi
wrmsr
ret


lapic_read:
mov rax, [rel APIC_base]
add rax, rdi
mov eax, [rax]
ret

lapic_write:
mov rax, [rel APIC_base]
add rax, rdi
mov dword [rax], esi
ret

ioapic_read:
mov rax, [rel IO_APIC]
add rax, rdi
mov eax, [rax]
ret

ioapic_write:
mov rax, [rel IO_APIC]
add rax, rdi
mov dword [rax], esi
ret

enable_interrupts:
sti
ret

disable_interrupts:
cli
ret



MMIO_read64:
add rdi, rsi
mov rax, [rdi]
ret

MMIO_write64:
add rdi, rsi
mov [rdi], rdx
ret

MMIO_read32:
add rdi, rsi
mov eax, [rdi]
ret

MMIO_write32:
add rdi, rsi
mov [rdi], edx
ret

MMIO_read16:
add rdi, rsi
mov ax, [rdi]
movzx eax, ax
ret

MMIO_write16:
add rdi, rsi
mov [rdi], dx
ret

MMIO_read8:
add rdi, rsi
mov al, [rdi]
movzx eax, al
ret

MMIO_write8:
add rdi, rsi
mov [rdi], dl
ret

Bsf:
test rdi, rdi
jz no_bit
bsf rax, rdi
ret
no_bit:
mov rax, 64
ret

read_tsc:
rdtsc
mov [rel low], eax
mov [rel high], edx
mov eax, [rel high]
shl rax, 32
mov edx, [rel low]
add rax, rdx
ret

low dd 0
high dd 0

tsc_freq:
push rbx
mov eax, 0x15  ; cpuid leaf 0x15
cpuid
test eax, eax
jz .invalid
test ebx, ebx
jz .invalid
test ecx, ecx
jz .invalid
xor edx, edx
mov esi, eax ; store eax in esi for later use
mov eax, ebx
mul ecx ; multiply eax by ecx
div esi ;  divide by esi to get the tsc frequency
mov [rel low], eax
mov [rel high], edx
mov eax, [rel high]
shl rax, 32
mov edx, [rel low]
add rax, rdx
pop rbx
ret

.invalid:
mov eax, 0x3B9ACA00 ; 1 ghz as an assumption
pop rbx
ret



; SSE section
; for inline comments use ; instead
; no need for semicolons in assembly

CR0_EM equ 0x4
CR0_MP equ 0x2
CR4_OSFXR equ 1 << 9
CR4_OSXMMEXCPT equ 1 << 10


sse_support db 0

sse_add_support:

    ; configure cr0 bits
    mov rax, cr0

    and rax, ~CR0_EM ; clear emulation mode
    or rax, CR0_MP ; set monitor coproccessor

    mov cr0, rax


    ; configure cr4 bits
    mov rax, cr4

    or rax, CR4_OSFXR ; enable restoring SSE states for exeception handlers
    or rax, CR4_OSXMMEXCPT ; enable unmasked SIMD floating point execeptions

    mov cr4, rax
    mov byte [rel sse_support], 1
    ret

    

