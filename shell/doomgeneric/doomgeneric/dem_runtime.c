#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// The kernel filesystem ABI uses its own stat structure and descriptor numbers.
struct fs_stat {
    uint32_t mode;
    uint32_t reserved;
    uint64_t size;
    int64_t mtime;
};

extern int fs_open(const char *path, int flags, unsigned mode);
extern int64_t fs_read(int fd, void *buffer, uint64_t count);
extern int64_t fs_write(int fd, const void *buffer, uint64_t count);
extern int64_t fs_seek(int fd, int64_t offset, int whence);
extern int fs_close(int fd);
extern int fs_stat(const char *path, struct fs_stat *entry);
extern void stdout_write(char *buffer, int count);
extern void sys_exit(int status);
extern void restore_stdout(void);

int open(const char *path, int flags, ...)
{
    int dem_flags = flags & O_ACCMODE;
    unsigned mode = 0;
    if (flags & O_CREAT) {
        va_list args;
        va_start(args, flags);
        mode = va_arg(args, unsigned int);
        va_end(args);
        dem_flags |= 0x04;
        if (flags & O_EXCL)
            dem_flags |= 0x08;
    }
    if (flags & O_TRUNC)
        dem_flags |= 0x10;
    if (flags & O_APPEND)
        dem_flags |= 0x20;

    int fd = fs_open(path, dem_flags, mode);
    if (fd >= 0)
        return fd + 3;
    errno = -fd;
    return -1;
}

static int64_t file_result(int64_t result)
{
    if (result < 0)
        errno = EIO;
    return result;
}

ssize_t read(int fd, void *buffer, size_t count)
{
    if (fd >= 3)
        return file_result(fs_read(fd - 3, buffer, count));
    errno = EBADF;
    return -1;
}

ssize_t write(int fd, const void *buffer, size_t count)
{
    if (fd == STDOUT_FILENO || fd == STDERR_FILENO) {
        if (count > INT_MAX) {
            errno = EINVAL;
            return -1;
        }
        stdout_write((char *)buffer, (int)count);
        return count;
    }
    if (fd >= 3)
        return file_result(fs_write(fd - 3, buffer, count));
    errno = EBADF;
    return -1;
}

off_t lseek(int fd, off_t offset, int whence)
{
    if (fd >= 3)
        return file_result(fs_seek(fd - 3, offset, whence));
    errno = EBADF;
    return -1;
}

int close(int fd)
{
    if (fd >= 3)
        return file_result(fs_close(fd - 3));
    errno = EBADF;
    return -1;
}

int stat(const char *path, struct stat *info)
{
    struct fs_stat entry;
    if (fs_stat(path, &entry) != 0) {
        errno = ENOENT;
        return -1;
    }
    *info = (struct stat){ .st_mode = entry.mode, .st_size = entry.size,
                          .st_mtime = entry.mtime };
    return 0;
}

int mkdir(const char *path, mode_t mode)
{
    (void)path;
    (void)mode;
    errno = ENOSYS;
    return -1;
}

int remove(const char *path)
{
    return unlink(path);
}

void _exit(int status)
{
    restore_stdout();
    sys_exit(status);
    __builtin_unreachable();
}

void exit(int status)
{
    _exit(status);
}

void *memcpy(void *dest, const void *src, size_t length)
{
    unsigned char *out = dest;
    const unsigned char *in = src;
    for (size_t i = 0; i < length; ++i)
        out[i] = in[i];
    return dest;
}

void *memset(void *dest, int value, size_t length)
{
    unsigned char *out = dest;
    for (size_t i = 0; i < length; ++i)
        out[i] = (unsigned char)value;
    return dest;
}

int memcmp(const void *left, const void *right, size_t length)
{
    const unsigned char *a = left;
    const unsigned char *b = right;
    for (size_t i = 0; i < length; ++i) {
        if (a[i] != b[i])
            return a[i] - b[i];
    }
    return 0;
}

char *strdup(const char *text)
{
    size_t size = strlen(text) + 1;
    char *copy = malloc(size);
    if (copy)
        memcpy(copy, text, size);
    return copy;
}

char *strrchr(const char *text, int ch)
{
    const char *last = NULL;
    do {
        if ((unsigned char)*text == (unsigned char)ch)
            last = text;
    } while (*text++);
    return (char *)last;
}

double atof(const char *text)
{
    return strtod(text, NULL);
}

double fabs(double value)
{
    return __builtin_fabs(value);
}

struct format_buffer {
    char *text;
    size_t size;
    size_t used;
};

static void format_char(struct format_buffer *out, char ch)
{
    if (out->size && out->used < out->size - 1)
        out->text[out->used] = ch;
    ++out->used;
}

static void format_repeat(struct format_buffer *out, char ch, int count)
{
    while (count-- > 0)
        format_char(out, ch);
}

int vsnprintf(char *buffer, size_t size, const char *format, va_list args)
{
    struct format_buffer out = { buffer, size, 0 };
    while (*format) {
        if (*format != '%') {
            format_char(&out, *format++);
            continue;
        }

        ++format;
        int left = *format == '-';
        if (left)
            ++format;
        int zero = *format == '0';
        int width = 0;
        while (*format >= '0' && *format <= '9')
            width = width * 10 + (*format++ - '0');
        int precision = -1;
        if (*format == '.') {
            ++format;
            precision = 0;
            while (*format >= '0' && *format <= '9')
                precision = precision * 10 + (*format++ - '0');
        }
        char length = 0;
        if (*format == 'h' || *format == 'l' || *format == 'z')
            length = *format++;
        if (!*format)
            break;

        char spec = *format++;
        if (spec == '%' || spec == 'c') {
            int ch = spec == '%' ? '%' : va_arg(args, int);
            format_char(&out, (char)ch);
            continue;
        }
        if (spec == 's') {
            const char *text = va_arg(args, const char *);
            if (!text)
                text = "(null)";
            int count = 0;
            while ((precision < 0 || count < precision) && text[count])
                ++count;
            if (!left)
                format_repeat(&out, ' ', width - count);
            for (int i = 0; i < count; ++i)
                format_char(&out, text[i]);
            if (left)
                format_repeat(&out, ' ', width - count);
            continue;
        }

        uint64_t number;
        const char *prefix = "";
        if (spec == 'd' || spec == 'i') {
            int64_t value = length == 'l' || length == 'z' ? va_arg(args, long) : va_arg(args, int);
            if (length == 'h')
                value = (short)value;
            if (value < 0)
                prefix = "-";
            number = value < 0 ? 0 - (uint64_t)value : (uint64_t)value;
        } else if (spec == 'p') {
            prefix = "0x";
            number = (uintptr_t)va_arg(args, void *);
        } else if (spec == 'u' || spec == 'o' || spec == 'x' || spec == 'X') {
            number = length == 'l' || length == 'z' ? va_arg(args, unsigned long)
                                                     : va_arg(args, unsigned int);
            if (length == 'h')
                number = (unsigned short)number;
        } else {
            if (size)
                buffer[out.used < size ? out.used : size - 1] = '\0';
            return -1;
        }

        unsigned base = spec == 'o' ? 8 : (spec == 'x' || spec == 'X' || spec == 'p') ? 16 : 10;
        const char *digits = spec == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
        char reversed[24];
        int count = 0;
        if (number || precision != 0) {
            do {
                reversed[count++] = digits[number % base];
                number /= base;
            } while (number);
        }
        int pad_zeroes = precision > count ? precision - count : 0;
        int pad_spaces = width - count - pad_zeroes - (int)strlen(prefix);
        if (zero && !left && precision < 0 && pad_spaces > 0) {
            pad_zeroes = pad_spaces;
            pad_spaces = 0;
        }
        if (!left)
            format_repeat(&out, ' ', pad_spaces);
        while (*prefix)
            format_char(&out, *prefix++);
        format_repeat(&out, '0', pad_zeroes);
        while (count)
            format_char(&out, reversed[--count]);
        if (left)
            format_repeat(&out, ' ', pad_spaces);
    }
    if (size)
        buffer[out.used < size ? out.used : size - 1] = '\0';
    return (int)out.used;
}

int vim_vsnprintf(char *buffer, size_t size, const char *format, va_list args)
{
    return vsnprintf(buffer, size, format, args);
}

int snprintf(char *buffer, size_t size, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int result = vsnprintf(buffer, size, format, args);
    va_end(args);
    return result;
}

int vfprintf(FILE *file, const char *format, va_list args)
{
    char buffer[512];
    va_list copy;
    va_copy(copy, args);
    int length = vsnprintf(buffer, sizeof(buffer), format, copy);
    va_end(copy);
    if (length < 0)
        return length;

    char *text = buffer;
    if ((size_t)length >= sizeof(buffer)) {
        text = malloc((size_t)length + 1);
        if (!text)
            return -1;
        vsnprintf(text, (size_t)length + 1, format, args);
    }
    size_t written = fwrite(text, 1, length, file);
    if (text != buffer)
        free(text);
    return written == (size_t)length ? length : -1;
}
