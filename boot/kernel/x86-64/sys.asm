BITS 64

global get_syscall
global enter_userspace
global resume_userspace

extern save_registers
extern restore_registers
extern SaveProccessRegs

extern current_proccess
extern render_rights

extern mode
extern kernel_stack
extern sse_support
extern current_user_rsp
extern kprintf
extern read_key
extern memory_services
extern realloc
extern get_dateAndTime
extern print_physical_memory_stats
extern acpi_services
extern ls
extern backspace
extern fs_open
extern fs_read
extern fs_write
extern fs_seek
extern fs_close
extern stat
extern fs_start
extern print_proccess_mem
extern print_drives
extern beep
extern set_begin
extern read_freq
extern write
extern getshellsize
extern cursor_Setpos
extern move_cursor
extern Cursor_Getpos
extern clear_screen
extern cpy_memcons
extern get_memcons_size
extern draw_cursor
extern ClearRow
extern set_fb
extern sys_present
extern timer_read
extern restore_stdout
extern set_timeout
extern get_max_ticks
extern stream
extern poll_stop
extern set_volume
extern get_volume
extern get_vendor
extern get_snd_pci
extern stop_playback
extern plat_ms
extern udelay

extern sys_exit

extern sleep_ms

section .text

get_syscall:
lea rax, [rel syscall_entry]
ret

enter_userspace:
mov ax, 0x1B ; set user data segment
mov ds, ax
mov es, ax

push qword 0x1B ; ss
push rdi ; user rsp
push qword 0x202 ; rflags
push qword 0x23 ;  CS
push qword 0x40000028 ; rip
iretq

resume_userspace:
mov ax, 0x1B
mov ds, ax
mov es, ax

push qword 0x1B
push rdi ; user RSP after the saved registers
push rdx ; user RFLAGS
push qword 0x23
push rsi ; user RIP
call restore_registers
iretq


_start_syscall:
call save_registers
; Preserve fs_start arguments across the call that saves the parent state.
push rdi
push rsi
mov rdi, [rsp + 24] ; return RIP
mov rsi, [rsp + 16] ; return RFLAGS
call SaveProccessRegs
pop rsi
pop rdi
call fs_start
jmp exit

save_sysnum dq 0


exit_vga_stub:
pop rax
cmp dword [rel save_sysnum], 16
jne vga_exit
mov eax, 1 ; set_fb failed because the caller does not own the display
jmp vga_exit


vga_dispatcher:
sub rsp, 8
mov dword [rel save_sysnum + 4], 0 ; only low 32 bits


push rax
mov eax, dword [rel current_proccess]
cmp eax, dword [rel render_rights]
jne exit_vga_stub
pop rax

cmp dword [rel mode], 0
jne skip_stdout

; kprintf
cmp qword [rel save_sysnum], 0
jne skip_kprintf
call kprintf
jmp vga_exit
skip_kprintf:


; mem_print
cmp qword [rel save_sysnum], 1
jne skip_mem
call print_physical_memory_stats
call print_proccess_mem
jmp vga_exit
skip_mem:


; ls
cmp qword [rel save_sysnum], 2
jne skip_ls
call ls
jmp vga_exit
skip_ls:


; backspace
cmp qword [rel save_sysnum], 3
jne skip_backspace
call backspace
jmp vga_exit
skip_backspace:


; print_drives()
cmp qword [rel save_sysnum], 4
jne skip_print_drives
call print_drives
jmp vga_exit
skip_print_drives:


; sys_begin()
cmp qword [rel save_sysnum], 5
jne skip_sysbegin
call set_begin
jmp vga_exit
skip_sysbegin:


cmp qword [rel save_sysnum], 6
jne skip_write ; sys_write to stdout
call write
jmp vga_exit
skip_write:


cmp qword [rel save_sysnum], 7
jne skip_getshell
call getshellsize ; get rows and coulmns
jmp vga_exit
skip_getshell:


cmp qword [rel save_sysnum], 8
jne skip_cursor_setpos
call cursor_Setpos ; syscall to set up the cursor position
jmp vga_exit
skip_cursor_setpos:


cmp qword [rel save_sysnum], 9
jne skip_move_cursor
call move_cursor ; syscall to move the cursor
jmp vga_exit
skip_move_cursor:


cmp qword [rel save_sysnum], 10
jne skip_Getpos
call Cursor_Getpos ; syscall to get current cursor row and coulmn as a single 64-bit qword
jmp vga_exit
skip_Getpos:


cmp qword [rel save_sysnum], 11
jne skip_clear
call clear_screen ; syscall to clear screen
jmp vga_exit
skip_clear:


cmp qword [rel save_sysnum], 12
jne skip_memcons
call cpy_memcons ; syscall to initialize and get the memory console buffer
jmp vga_exit
skip_memcons:


cmp qword [rel save_sysnum], 13
jne skip_memcons_size
call get_memcons_size ; syscall to get memcons_size
jmp vga_exit
skip_memcons_size:


cmp qword [rel save_sysnum], 14
jne skip_draw_cursor ; syscall to draw_cursor
call draw_cursor
jmp vga_exit
skip_draw_cursor:


cmp qword [rel save_sysnum], 15
jne skip_clear_row
call ClearRow  ; syscall to clear row
jmp vga_exit
skip_clear_row:


skip_stdout:

cmp qword [rel save_sysnum], 16
jne skip_fb
call set_fb ; syscall to request framebuffer
jmp vga_exit
skip_fb:


cmp dword [rel mode], 1
jne skip_fb_present

cmp qword [rel save_sysnum], 17
jne skip_present
call sys_present ; sys to present user framebuffer
jmp vga_exit
skip_present:


skip_fb_present:


cmp qword [rel save_sysnum], 18
jne skip_restore
call restore_stdout ; syscall to restore STDOUT text mode
jmp vga_exit
skip_restore:

vga_exit:
add rsp, 8
ret


memory_dispatcher:
sub rsp, 8    
mov dword [rel save_sysnum + 4], 0 ; keep only low dword

cmp qword [rel save_sysnum], 0
jne skip_mem_ser
call memory_services
jmp memory_exit
skip_mem_ser:


cmp qword [rel save_sysnum], 1
jne skip_realloc
call realloc
jmp memory_exit
skip_realloc:

memory_exit:
add rsp, 8
ret


time_dispatcher:
sub rsp, 8
mov dword [rel save_sysnum + 4], 0 ; keep only low dword

cmp qword [rel save_sysnum], 0
jne skip_sleep
call sleep_ms
jmp time_exit
skip_sleep:


cmp qword [rel save_sysnum], 1
jne skip_date
call get_dateAndTime
jmp time_exit
skip_date:



cmp qword [rel save_sysnum], 2
jne skip_readfreq
call read_freq
jmp time_exit
skip_readfreq:

cmp qword [rel save_sysnum], 3
jne skip_read
call timer_read
jmp time_exit
skip_read:


cmp qword [rel save_sysnum], 4
jne skip_max
call get_max_ticks
jmp time_exit
skip_max:


cmp qword [rel save_sysnum], 5
jne skip_udelay
call udelay
jmp time_exit
skip_udelay:


cmp qword [rel save_sysnum], 6
jne skip_plat
call plat_ms
jmp time_exit
skip_plat:

time_exit:
add rsp, 8
ret



fs_dispatcher:
sub rsp, 8
mov dword [rel save_sysnum + 4], 0


; fs_open()
cmp qword [rel save_sysnum], 0
jne skip_fs_open
call fs_open
jmp fs_exit
skip_fs_open:


; fs_read()
cmp qword [rel save_sysnum], 1
jne skip_fs_read
call fs_read
jmp fs_exit
skip_fs_read:


; fs_write()
cmp qword [rel save_sysnum], 2
jne skip_fs_write
call fs_write
jmp fs_exit
skip_fs_write:



; fs_seek()
cmp qword [rel save_sysnum], 3
jne skip_fs_seek
call fs_seek
jmp fs_exit
skip_fs_seek:


; fs_close()
cmp qword [rel save_sysnum], 4
jne skip_fs_close
call fs_close
jmp fs_exit
skip_fs_close:



; fs_start()
cmp qword [rel save_sysnum], 5
jne skip_fs_start
add rsp, 16 ; discard dispatcher padding and return address
jmp _start_syscall
skip_fs_start:



; get stat of file
cmp qword [rel save_sysnum], 6
jne skip_fs_stat
call stat
jmp fs_exit
skip_fs_stat:


fs_exit:
add rsp, 8
ret


snd_dispatcher:
sub rsp, 8
mov dword [rel save_sysnum + 4], 0

; stream()
cmp qword [rel save_sysnum], 0
jne skip_stream
mov rcx, r10
call stream
jmp snd_exit
skip_stream:


; poll()
cmp qword [rel save_sysnum], 1
jne skip_polling
call poll_stop
jmp snd_exit 
skip_polling:


; set_volume()
cmp qword [rel save_sysnum], 2
jne skip_set_vol
call set_volume
jmp snd_exit
skip_set_vol:


; get_volume()
cmp qword [rel save_sysnum], 3
jne skip_get_vol
call get_volume
jmp snd_exit
skip_get_vol:


; get_vendor string
cmp qword [rel save_sysnum], 4
jne skip_get_ven
call get_vendor
jmp snd_exit
skip_get_ven:


; get controller pci address
cmp qword [rel save_sysnum], 5
jne skip_get_snd_pci
call get_snd_pci
jmp snd_exit
skip_get_snd_pci:


; stop playback
cmp qword [rel save_sysnum], 6
jne skip_stop
call stop_playback
jmp snd_exit
skip_stop:
    

snd_exit:
add rsp, 8
ret

syscall_entry:
push rax
push rbx
push rcx
push rdx
push rsi
push rdi
push rbp
push r8
push r9
push r10
push r11
push r12
push r13
push r14
push r15

mov [rel current_user_rsp], rsp       ; Save user RSP
mov rsp, [rel kernel_stack]

and rsp, -16

; Keep the FXSAVE area on the kernel stack, outside the user register frame.
sub rsp, 512
cmp byte [rel sse_support], 1
jne .skip_fxsave
fxsave64 [rsp]
.skip_fxsave:

push rcx ; preserve syscall return state
push r11


mov qword [rel save_sysnum], rax

shr rax, 32

cmp rax, 0
jne skip_vga
call vga_dispatcher
jmp exit
skip_vga:


cmp rax, 1
jne skip_get_key
call read_key  ; key services
jmp exit
skip_get_key:


cmp rax, 2
jne skip_memory  ; sys_memory
call memory_dispatcher
jmp exit
skip_memory:


cmp rax, 3
jne skip_time ; timer and clock services
call time_dispatcher
jmp exit
skip_time:

cmp rax, 4 ; sys_exit
jne skip_sysexit
call sys_exit
skip_sysexit:


cmp rax, 5 ; acpi services
jne skip_acpi
call acpi_services
jmp exit
skip_acpi:


cmp rax, 6 ; filesystem services
jne skip_fs
call fs_dispatcher
jmp exit
skip_fs:

cmp rax, 7
jne skip_beep   ; sys_beep
call beep
jmp exit
skip_beep:


cmp rax, 8
jne skip_timeout
call set_timeout ; syscall to clear input buffers and set the input timeout
jmp exit
skip_timeout:


cmp rax, 9
jne skip_snd
call snd_dispatcher ; sound services
jmp exit
skip_snd:


exit:

cmp byte [rel sse_support], 1
jne .skip_fxrstor
fxrstor64 [rsp + 16] ; above the saved RCX and R11
.skip_fxrstor:

pop r11
pop rcx

mov rsp, [rel current_user_rsp]

pop r15
pop r14
pop r13
pop r12
pop r11
pop r10
pop r9
pop r8
pop rbp
pop rdi
pop rsi
pop rdx
pop rcx
pop rbx
add rsp, 8
sti ; re-enable interrupts
o64 sysret
