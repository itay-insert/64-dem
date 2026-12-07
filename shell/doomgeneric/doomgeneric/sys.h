#ifndef SYS_H
#define SYS_H
#include "uint_definitions.h"
#include "c_compat.h"

KERNEL_EXTERN_C_BEGIN

#include <stdbool.h>
#include "fs_flags.h"

typedef struct {
    u8 year, month, day;
    u8 hour, min, sec;
} rtc_data;

struct fs_stat {
    u32 mode;
    u32 reserved;
    u64 size;
    i64 mtime;
};


typedef struct {
    u16 segment;
    u8 bus;
    u8 device;
    u8 function;
} pci_address_t;

typedef struct {
    bool pci;
    pci_address_t address;
} pci_address_snd;

void kprintf(const char *str);
u8 read_key(bool ascii, bool wait);
void *malloc(u64 Size);
void free(void *alloc);
void *realloc(void *alloc, u64 old_size, u64 new_size);
void sys_exit(int r);
void sleep_ms(u64 ms);
rtc_data get_dateAndTime(void);
void print_mem(void);
void acpi(bool shutdown);
void ls(char *path);
void backspace(void);

int fs_open(const char *path, int flags, unsigned mode);
i64 fs_read(int fd, void *buffer, u64 count);
i64 fs_write(int fd, const void *buffer, u64 count);
i64 fs_seek(int fd, i64 offset, int whence);
int fs_close(int fd);
int fs_stat(const char *path, struct fs_stat *st);
void fs_start(int fd, u64 arg);
void print_drives(void);
void beep(unsigned int hz, u64 ms);
void set_begin(void);
u64 read_freq();
void stdout_write(char *buff, int len);
u64 getshellsize(void);
void cursor_Setpos(int coulmn, int row);
void move_cursor(int amt);
u64 Cursor_Getpos(void);
void clear_screen(void);
void get_memcons(void *buffer);
u64 get_memcons_size(void);
void draw_cursor(int color);
void clear_row(int row);
int set_fb(int hres, int vres, void *buff);
void sys_present(void);
u64 timer_read();
void restore_stdout(void);
void set_timeout(void);
u64 get_max_ticks(void);
bool stop_poll(void);
void stream(u8 hz, u8 mode, bool stereo, void *buffer, u64 length);
void set_volume(u32 amt);
u32 get_volume(void);
void get_snd_vendor(void *buffer);
pci_address_snd get_snd_pci(void);
void stop_playback(void);
void udelay(u32 us);
u32 plat_ms(void);


KERNEL_EXTERN_C_END

#endif
