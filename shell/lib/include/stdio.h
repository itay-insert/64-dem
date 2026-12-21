#ifndef SHELL_STDIO_H
#define SHELL_STDIO_H

#include "uint_definitions.h"
#include "c_compat.h"


KERNEL_EXTERN_C_BEGIN


#include "sys.h"

/* VGA formats: %d, %u, %ld, %lu, %b, %w, %ux, %lx, %s, %c, and %%. */
/* Hexadecimal output is uppercase and padded to 2, 4, 8, or 16 digits. */
int printf(const char *format, ...);

/* Parse a signed decimal prefix and clamp out-of-range results to the int limits. */
int atoi(const char *text);

static inline int stat(const char *path, struct fs_stat *st) {
    return fs_stat(path, st) == 0 ? 0 : -1;
}


static inline int get_size(char *str) {
    int count = 0;
    while (*str != '\0') {
        str++;
        count++;
    }
    return count;
}


static inline void *memcpy(const void *dest, const void *src, unsigned long size) {
    unsigned char *destination = (unsigned char *)dest;
    unsigned char *source = (unsigned char *)src;

    for (unsigned long i = 0; i < size; i++) 
        destination[i] = source[i];

    return (void *)dest;
}



static inline int memcmp(const void *ptr0, const void *ptr1, unsigned long size) {
    unsigned char *first = (unsigned char *)ptr0;
    unsigned char *second = (unsigned char *)ptr1;


    for (unsigned long i = 0; i < size; i++) 
        if (first[i] != second[i])
            return 1;
    
    return 0;
}



static inline int str_cmp(const char *ptr0, const char *ptr1) {
    while (*ptr0 != '\0' || *ptr1 != '\0') {
        if (*ptr0 != *ptr1)
            return (unsigned char)(*ptr0 - *ptr1);
            
        ptr0++;
        ptr1++;
    }

    return (unsigned char)(*ptr0 - *ptr1);
}


static inline void *memset(const void *ptr, int value, unsigned long size) {
    unsigned char val = (unsigned char)value;
    unsigned char *buff = (unsigned char *)ptr;
    
    for (unsigned long i = 0; i < size; i++) 
        buff[i] = val;

    return (void *)ptr;
}


extern const char *digits;

static inline unsigned int ascii_to_digit(char ch) {
    for (int i = 0; i < 10; i++) {
        if (ch == digits[i])
            return i;
    }

    return 0xFFFFFFFF; // for failure
}



static inline int mch_inchar(unsigned char *buff, int maxlen, long wtime, int tb_change_cnt) {
    if (maxlen > 256)
        return 0;

    int count = 0; 
    char key = 0;

    for (int i = 0; i < maxlen; i++) {
        if (wtime > 0) {
            for (int j = 0; j < wtime; j++) {
                count = mch_inchar(buff, maxlen, 0, tb_change_cnt);  
                if (count > 0)
                    return count;  
                sleep_ms(1);
            }
            return count;
        } else if (wtime == -1) {
            while (key == 0x00) {
                key = read_key(true, false);
            }

            buff[i] = key;
            wtime = 0;
        } else {
            key = read_key(true, false);
            if (key == 0)
                break;
            buff[i] = key;
        }

        count++;
    }

    return count;
}


static inline void mch_write(unsigned char *s, int len) {
    stdout_write((char *)s, len);
}


static inline void mch_sleep(long ms, int busy) {
    sleep_ms((u64)ms);
}

static inline void mch_exit(int r) {
    sys_exit(r);
}



static inline void CursorGet(int *row, int *coulmn) {
    u64 pos = Cursor_Getpos();
    *coulmn = (int)(pos &  0xFFFFFFFF);
    *row = (int)(pos >> 32);
}


static inline void Get(int *row, int *coulmn, u64 pos) {
    *coulmn = (int)(pos &  0xFFFFFFFF);
    *row = (int)(pos >> 32);
}


static inline void MoveCursor(int amt, int color) {
    move_cursor(amt);
    draw_cursor(color);
}

static inline int max(int a, int b) {
    if (a >= b)
        return a;
    else if (b > a)
        return b;
}


static inline int min(int a, int b) {
    if (a <= b)
        return a;
    else if (b < a)
        return b;
}


static inline void print_pci_address(pci_address_t address) {
    printf("%u:%u:%u.%u", (unsigned int)address.segment, (unsigned int)address.bus, 
(unsigned int)address.device, (unsigned int)address.function);
}


typedef struct {
    char riff[4];
    u32 SizeMinus8;
    char wave[4];
    char fmt[4];
    u32 FormatChunkSize;
    u16 AudioFormat;
    u16 Channels;
    u32 SampleRate;
    u32 ByteRate;
    u16 BlockAlign;
    u16 BitsPerSample;
} __attribute__((packed)) wav_header_t;



void play_song(char *file);

/* Play a complete PCM WAV held in caller-owned memory. The buffer must contain
 * all bytes declared by the RIFF header and can be reused after this call. */
void play_pcm(void *buffer);


static inline bool mem_zero_cmp(void *ptr, u64 size) {
    u8 *data = (u8 *)ptr;
    u64 zero_count = 0;

    for (u64 i = 0; i < size; i++)
        if (!data[i])
            zero_count++;


    return (zero_count == size);
}


static inline u8 shift_absolute_byte(u8 byte, int n) {
    if (n < 0)
        return (byte << -n);
    else 
        return (byte >> n);
}

KERNEL_EXTERN_C_END

#endif
