/*
 * libc.c - minimal freestanding C runtime (mem/str/printf)
 */
#include "libc.h"

void *memcpy(void *dest, const void *src, size_t n)
{
    char *d = (char *)dest;
    const char *s = (const char *)src;
    while (n--) {
        *d++ = *s++;
    }
    return dest;
}

void *memmove(void *dest, const void *src, size_t n)
{
    char *d = (char *)dest;
    const char *s = (const char *)src;
    if (d < s) {
        while (n--) {
            *d++ = *s++;
        }
    } else {
        d += n;
        s += n;
        while (n--) {
            *--d = *--s;
        }
    }
    return dest;
}

void *memset(void *dest, int value, size_t n)
{
    unsigned char c = (unsigned char)value;
    unsigned char *d = (unsigned char *)dest;
    while (n--) {
        *d++ = c;
    }
    return dest;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *pa = (const unsigned char *)a;
    const unsigned char *pb = (const unsigned char *)b;
    while (n--) {
        if (*pa != *pb) {
            return (int)*pa - (int)*pb;
        }
        pa++;
        pb++;
    }
    return 0;
}

size_t strlen(const char *s)
{
    size_t n = 0;
    while (*s++) {
        n++;
    }
    return n;
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

int strncmp(const char *a, const char *b, size_t n)
{
    while (n && *a && *a == *b) {
        a++;
        b++;
        n--;
    }
    return n ? (unsigned char)*a - (unsigned char)*b : 0;
}

char *strcpy(char *dest, const char *src)
{
    char *d = dest;
    while ((*d++ = *src++)) {
        /* nothing */
    }
    return dest;
}

char *strncpy(char *dest, const char *src, size_t n)
{
    char *d = dest;
    while (n-- && (*d++ = *src++)) {
        /* nothing */
    }
    return dest;
}

char *strcat(char *dest, const char *src)
{
    char *d = dest;
    while (*d) {
        d++;
    }
    while ((*d++ = *src++)) {
        /* nothing */
    }
    return dest;
}

char *strchr(const char *s, int c)
{
    for (;; s++) {
        if (*s == (char)c) {
            return (char *)s;
        }
        if (*s == '\0') {
            return 0;
        }
    }
}

/* ------------------------------------------------------------------ */
/* mini printf                                                         */
/* ------------------------------------------------------------------ */

typedef struct {
    char *buf;
    size_t size;
    size_t pos;
} out_t;

static void out_putc(out_t *o, char c)
{
    if (o->pos + 1 < o->size) {
        o->buf[o->pos] = c;
    }
    o->pos++;
    if (o->pos < o->size) {
        o->buf[o->pos] = '\0';
    }
}

static void out_puts(out_t *o, const char *s)
{
    while (*s) {
        out_putc(o, *s++);
    }
}

static void out_uint(out_t *o, unsigned long value, int base, int upper,
                     int width, int zero_pad, const char *prefix)
{
    char tmp[40];
    int len = 0;
    static const char lower[] = "0123456789abcdef";
    static const char upper_digits[] = "0123456789ABCDEF";
    const char *digits = upper ? upper_digits : lower;
    int prelen = 0;

    if (prefix) {
        while (prefix[prelen]) {
            prelen++;
        }
    }

    if (value == 0) {
        tmp[len++] = '0';
    } else {
        unsigned long v = value;
        while (v) {
            tmp[len++] = digits[v % (unsigned)base];
            v /= (unsigned)base;
        }
    }

    int total = len + prelen;
    int pad = width > total ? width - total : 0;

    if (!zero_pad) {
        while (pad-- > 0) {
            out_putc(o, ' ');
        }
    }

    if (prefix) {
        out_puts(o, prefix);
    }

    if (zero_pad) {
        while (pad-- > 0) {
            out_putc(o, '0');
        }
    }

    while (len-- > 0) {
        out_putc(o, tmp[len]);
    }
}

static void out_sint(out_t *o, long value, int width, int zero_pad, int force_sign)
{
    unsigned long uv;
    char sign = 0;

    if (value < 0) {
        sign = '-';
        uv = (unsigned long)(-value);
    } else {
        sign = force_sign ? '+' : 0;
        uv = (unsigned long)value;
    }

    char tmp[20];
    int len = 0;
    if (uv == 0) {
        tmp[len++] = '0';
    } else {
        while (uv) {
            tmp[len++] = '0' + (char)(uv % 10);
            uv /= 10;
        }
    }

    int pad = width > (len + (sign ? 1 : 0)) ? width - (len + (sign ? 1 : 0)) : 0;
    if (!zero_pad) {
        while (pad-- > 0) {
            out_putc(o, ' ');
        }
    }
    if (sign) {
        out_putc(o, sign);
    }
    if (zero_pad) {
        while (pad-- > 0) {
            out_putc(o, '0');
        }
    }
    while (len-- > 0) {
        out_putc(o, tmp[len]);
    }
}

int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    out_t o;
    o.buf = buf;
    o.size = size;
    o.pos = 0;
    if (size) {
        o.buf[0] = '\0';
    }

    while (*fmt) {
        if (*fmt != '%') {
            out_putc(&o, *fmt++);
            continue;
        }

        fmt++;

        int left_align = 0;
        int zero_pad = 0;
        int force_sign = 0;
        int width = 0;
        int precision = -1;

        /* flags */
        for (;; fmt++) {
            if (*fmt == '-') {
                left_align = 1;
            } else if (*fmt == '0') {
                zero_pad = 1;
            } else if (*fmt == '+') {
                force_sign = 1;
            } else if (*fmt == ' ') {
                /* space flag: ignore (fall back to sign-less) */
            } else {
                break;
            }
        }

        /* width */
        while (*fmt >= '0' && *fmt <= '9') {
            width = width * 10 + (*fmt - '0');
            fmt++;
        }

        /* precision */
        if (*fmt == '.') {
            precision = 0;
            fmt++;
            while (*fmt >= '0' && *fmt <= '9') {
                precision = precision * 10 + (*fmt - '0');
                fmt++;
            }
        }

        /* length modifier (ignored on 32-bit: l == int) */
        if (*fmt == 'l' || *fmt == 'h' || *fmt == 'z') {
            fmt++;
        }

        char conv = *fmt++;
        switch (conv) {
        case 'd':
        case 'i':
            out_sint(&o, va_arg(ap, int), width, zero_pad, force_sign);
            break;
        case 'u':
            out_uint(&o, (unsigned long)va_arg(ap, unsigned int), 10, 0, width, zero_pad, 0);
            break;
        case 'o':
            out_uint(&o, (unsigned long)va_arg(ap, unsigned int), 8, 0, width, zero_pad, 0);
            break;
        case 'x':
            out_uint(&o, (unsigned long)va_arg(ap, unsigned int), 16, 0, width, zero_pad, 0);
            break;
        case 'X':
            out_uint(&o, (unsigned long)va_arg(ap, unsigned int), 16, 1, width, zero_pad, 0);
            break;
        case 'p':
            out_puts(&o, "0x");
            out_uint(&o, (unsigned long)va_arg(ap, void *), 16, 0, 8, 1, 0);
            break;
        case 'c':
            out_putc(&o, (char)va_arg(ap, int));
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (!s) {
                s = "(null)";
            }
            if (precision >= 0) {
                int n = 0;
                while (*s && n < precision) {
                    out_putc(&o, *s++);
                    n++;
                }
            } else {
                out_puts(&o, s);
            }
            break;
        }
        case '%':
            out_putc(&o, '%');
            break;
        default:
            out_putc(&o, '%');
            out_putc(&o, conv);
            break;
        }
        (void)left_align;
    }

    if (size) {
        o.buf[o.pos] = '\0';
    }
    return (int)o.pos;
}

int snprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return n;
}

/* ------------------------------------------------------------------ */
/* ARM EABI aliases (some GCC code paths emit these)                   */
/* ------------------------------------------------------------------ */

void __aeabi_memcpy(void *dest, const void *src, size_t n)   { memcpy(dest, src, n); }
void __aeabi_memcpy4(void *dest, const void *src, size_t n)  { memcpy(dest, src, n); }
void __aeabi_memcpy8(void *dest, const void *src, size_t n)  { memcpy(dest, src, n); }
void __aeabi_memmove(void *dest, const void *src, size_t n)  { memmove(dest, src, n); }
void __aeabi_memmove4(void *dest, const void *src, size_t n) { memmove(dest, src, n); }
void __aeabi_memmove8(void *dest, const void *src, size_t n) { memmove(dest, src, n); }
void __aeabi_memset(void *dest, size_t n, int value)         { memset(dest, value, n); }
void __aeabi_memset4(void *dest, size_t n, int value)        { memset(dest, value, n); }
void __aeabi_memset8(void *dest, size_t n, int value)        { memset(dest, value, n); }
void __aeabi_memclr(void *dest, size_t n)                    { memset(dest, 0, n); }
void __aeabi_memclr4(void *dest, size_t n)                   { memset(dest, 0, n); }
void __aeabi_memclr8(void *dest, size_t n)                   { memset(dest, 0, n); }
