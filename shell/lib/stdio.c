#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include "sys.h"
#include "stdio.h"

const char *digits = "0123456789";

int atoi(const char *text) {
    while (*text == ' ' || (*text >= '\t' && *text <= '\r'))
        ++text;

    const bool negative = *text == '-';
    if (negative || *text == '+')
        ++text;

    const unsigned int limit = negative ? 0u - (unsigned int)INT_MIN : (unsigned int)INT_MAX;
    unsigned int value = 0;
    while (*text >= '0' && *text <= '9') {
        const unsigned int digit = *text - '0';
        if (value > (limit - digit) / 10u)
            return negative ? INT_MIN : INT_MAX;
        value = value * 10u + digit;
        ++text;
    }

    if (negative && value == limit)
        return INT_MIN;
    return negative ? -(int)value : (int)value;
}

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

struct wav_pcm {
    void *samples;
    u32 length;
    u8 rate;
    u8 mode;
    bool stereo;
};

static bool read_wav(int fd, const void *buffer, u64 offset, void *out, u64 size) {
    if (buffer) {
        memcpy(out, (const u8 *)buffer + offset, size);
        return true;
    }
    return fs_seek(fd, offset, SEEK_SET) >= 0 && fs_read(fd, out, size) == (i64)size;
}

static bool load_wav(int fd, const void *buffer, u64 size, struct wav_pcm *pcm) {
    wav_header_t header = {0};
    const u64 riff_size = offsetof(wav_header_t, fmt);
    const u64 format_offset = offsetof(wav_header_t, AudioFormat);
    const u64 format_size = sizeof(header) - format_offset;
    if (size < riff_size || !read_wav(fd, buffer, 0, &header, riff_size) ||
        memcmp(header.riff, "RIFF", 4) || memcmp(header.wave, "WAVE", 4))
        return false;

    const u64 end = (u64)header.SizeMinus8 + 8;
    if (end > size)
        return false;

    bool have_format = false;
    u64 data_offset = 0;
    u32 data_size = 0;
    for (u64 offset = riff_size; offset + 8 <= end;) {
        struct { char id[4]; u32 size; } chunk;
        if (!read_wav(fd, buffer, offset, &chunk, sizeof(chunk)))
            return false;
        offset += sizeof(chunk);
        const u64 padded_size = (u64)chunk.size + (chunk.size & 1);
        if (padded_size > end - offset)
            return false;

        if (!have_format && !memcmp(chunk.id, "fmt ", 4)) {
            if (chunk.size < format_size ||
                !read_wav(fd, buffer, offset, (char *)&header + format_offset, format_size))
                return false;
            have_format = true;
        } else if (!data_offset && !memcmp(chunk.id, "data", 4)) {
            data_offset = offset;
            data_size = chunk.size;
        }
        if (have_format && data_offset)
            break;
        offset += padded_size;
    }

    if (!have_format || !data_size || header.AudioFormat != 1 ||
        (header.Channels != 1 && header.Channels != 2) ||
        (header.BitsPerSample != 8 && header.BitsPerSample != 16) ||
        data_size % (header.Channels * (header.BitsPerSample / 8)))
        return false;

    u8 hz = 0;
    while (hz < sizeof(supported_hz) / sizeof(supported_hz[0]) &&
           supported_hz[hz] != header.SampleRate)
        ++hz;
    if (hz == sizeof(supported_hz) / sizeof(supported_hz[0]))
        return false;

    void *samples = malloc(data_size);
    if (!samples)
        return false;
    if (!read_wav(fd, buffer, data_offset, samples, data_size)) {
        free(samples);
        return false;
    }

    *pcm = (struct wav_pcm){samples, data_size, hz,
                           header.BitsPerSample == 8 ? BIT8 : BIT16, header.Channels == 2};
    return true;
}

void play_song(char *file) {
    int fd = fs_open(file, RD_ONLY, 0);
    if (fd < 0) {
        printf("stdio: play_song(): cannot open %s\n", file);
        return;
    }

    struct fs_stat st;
    struct wav_pcm pcm;
    bool loaded = fs_stat(file, &st) == 0 && load_wav(fd, NULL, st.size, &pcm);
    fs_close(fd);
    if (loaded)
        stream(pcm.rate, pcm.mode, pcm.stereo, pcm.samples, pcm.length);
    else
        printf("stdio: play_song(): cannot load PCM WAV %s\n", file);
}

void play_pcm(void *buffer) {
    struct wav_pcm pcm;
    if (buffer && load_wav(-1, buffer, UINT64_MAX, &pcm))
        stream(pcm.rate, pcm.mode, pcm.stereo, pcm.samples, pcm.length);
    else
        printf("stdio: play_pcm(): cannot load PCM WAV\n");
}
