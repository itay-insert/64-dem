#include <stdarg.h>
#include <stddef.h>
#include "sys.h"
#include "stdio.h"

const char *digits = "0123456789";

int printf(const char *format, ...) {
    char output[256];
    size_t used = 0;
    int count = 0;
    va_list args;
    va_start(args, format);

    /* Bounded stack buffering avoids one syscall per character and malloc. */
#define EMIT(value) do {                         \
    char emitted = (char)(value);                \
    if (emitted != '\0') {                       \
        output[used++] = emitted;                \
        ++count;                                \
        if (used == sizeof(output) - 1) {        \
            output[used] = '\0';                \
            kprintf(output);                    \
            used = 0;                           \
        }                                       \
    }                                           \
} while (0)

    if (!format) format = "(null)";
    while (*format) {
        if (*format != '%') {
            EMIT(*format++);
            continue;
        }

        const char *specifier = format++;
        unsigned long number = 0;
        unsigned base = 10;
        unsigned width = 0;
        int negative = 0;

        switch (*format) {
        case 's': {
            const char *string = va_arg(args, const char *);
            if (!string) string = "(null)";
            while (*string) EMIT(*string++);
            ++format;
            continue;
        }
        case 'c':
            EMIT(va_arg(args, int));
            ++format;
            continue;
        case '%':
            EMIT('%');
            ++format;
            continue;
        case 'd': {
            int value = va_arg(args, int);
            negative = value < 0;
            number = negative ? 0u - (unsigned)value : (unsigned)value;
            break;
        }
        case 'u':
            number = va_arg(args, unsigned int);
            if (format[1] == 'x') {
                ++format;
                base = 16;
                width = 8;
            }
            break;
        case 'b':
            number = (unsigned char)va_arg(args, int);
            base = 16;
            width = 2;
            break;
        case 'w':
            number = (unsigned short)va_arg(args, int);
            base = 16;
            width = 4;
            break;
        case 'l':
            if (format[1] == 'd') {
                long value = va_arg(args, long);
                negative = value < 0;
                number = negative ? 0ul - (unsigned long)value : (unsigned long)value;
                ++format;
            } else if (format[1] == 'u') {
                number = va_arg(args, unsigned long);
                ++format;
            } else if (format[1] == 'x') {
                number = va_arg(args, u64);
                base = 16;
                width = 16;
                ++format;
            } else {
                EMIT('%');
                EMIT('l');
                ++format;
                continue;
            }
            break;
        default:
            /* Keep unsupported formats literal, including a trailing %. */
            EMIT(*specifier);
            continue;
        }

        ++format;
        if (negative) EMIT('-');
        char digits[20]; // Maximum unsigned 64-bit decimal length.
        unsigned length = 0;
        do {
            digits[length++] = "0123456789ABCDEF"[number % base];
            number /= base;
        } while (number);
        while (length < width) digits[length++] = '0';
        while (length) EMIT(digits[--length]);
    }

    if (used) {
        output[used] = '\0';
        kprintf(output);
    }
    va_end(args);
#undef EMIT
    return count;
}



u32 supported_hz[7] = {
    8000,
    11025,
    16000,
    22050,
    32000,
    44100,
    48000
};

#define BIT8 0
#define BIT16 1

void play_song(char *file) {
   
    int fd = fs_open(file, RD_WR, 0666);
    struct fs_stat st;
    if (fs_stat(file, &st) != 0) {
        printf("stdio: play_song(): failed to get stat for file %s\n", file);
        fs_close(fd);
        return;
    }

    u64 index = 0;
    u64 size = st.size;
    char *file_buff = (char *)malloc(size);

    fs_read(fd, file_buff, size);

    wav_header_t *header = (wav_header_t *)file_buff;

    if (header->BitsPerSample != 8 && header->BitsPerSample != 16) {
        printf("stdio: play_song(): unsupported bit format in file %s\n", file);
        free(file_buff);
        return;
    }


    if (header->Channels != 1 && header->Channels != 2) {
        printf("stdio: play_song(): unsupported number of channels in file %s\n", file);
        free(file_buff);
        return;
    }


    u8 mode = (header->BitsPerSample == 8) ? BIT8 : BIT16;
    bool stereo = (header->Channels == 2);
    u8 hz = 0xFF;

    for (u8 i = 0; i < 7; i++) {
        if (supported_hz[i] == header->SampleRate) {
            hz = i;
            break;
        }
    }

    if (hz == 0xFF) {
        printf("stdio: play_song(): unsupported hz %u in file %s\n", header->SampleRate, file);
        free(file_buff);
        return;
    }

    void *new_buff = malloc(size-44);
    memcpy(new_buff, file_buff+44, size-44);
    free(file_buff);

    stream(hz, mode, stereo, new_buff, size-44);
}