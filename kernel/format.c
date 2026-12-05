#include <kernel/log.h>
#include <stdint.h>

struct output {
    char *buffer;
    size_t capacity;
    size_t length;
};

static void emit(struct output *out, char c) {
    if (out->capacity && out->length < out->capacity - 1)
        out->buffer[out->length] = c;
    if (out->length < SIZE_MAX)
        out->length++;
}

static void emit_string(struct output *out, const char *s) {
    if (!s)
        s = "(null)";
    while (*s)
        emit(out, *s++);
}

static void emit_unsigned(struct output *out, uint64_t value, unsigned base) {
    char digits[64];
    size_t count = 0;
    do {
        unsigned digit = value % base;
        digits[count++] = (char)(digit < 10 ? '0' + digit : 'a' + digit - 10);
        value /= base;
    } while (value && count < sizeof(digits));
    while (count)
        emit(out, digits[--count]);
}

int kvsnprintf(char *buffer, size_t capacity, const char *format, __builtin_va_list args) {
    if (capacity && !buffer)
        return -1;
    struct output out = {.buffer = buffer, .capacity = capacity, .length = 0};
    if (!format)
        format = "(null format)";

    while (*format) {
        if (*format != '%') {
            emit(&out, *format++);
            continue;
        }
        format++;
        if (*format == '%') {
            emit(&out, '%');
            format++;
            continue;
        }

        enum { LEN_DEFAULT, LEN_LONG, LEN_LLONG, LEN_SIZE } length = LEN_DEFAULT;
        if (*format == 'z') {
            length = LEN_SIZE;
            format++;
        } else if (*format == 'l') {
            format++;
            length = LEN_LONG;
            if (*format == 'l') {
                length = LEN_LLONG;
                format++;
            }
        }

        char spec = *format;
        if (!spec) {
            emit(&out, '%');
            break;
        }
        format++;
        switch (spec) {
        case 's':
            if (length != LEN_DEFAULT) {
                emit(&out, '%');
                emit(&out, spec);
            } else {
                emit_string(&out, __builtin_va_arg(args, const char *));
            }
            break;
        case 'c':
            if (length != LEN_DEFAULT) {
                emit(&out, '%');
                emit(&out, spec);
            } else {
                emit(&out, (char)__builtin_va_arg(args, int));
            }
            break;
        case 'p':
            if (length != LEN_DEFAULT) {
                emit(&out, '%');
                emit(&out, spec);
            } else {
                emit_string(&out, "0x");
                emit_unsigned(&out, (uintptr_t) __builtin_va_arg(args, void *), 16);
            }
            break;
        case 'd': {
            int64_t value;
            if (length == LEN_LLONG)
                value = __builtin_va_arg(args, long long);
            else if (length == LEN_LONG)
                value = __builtin_va_arg(args, long);
            else if (length == LEN_SIZE)
                value = (int64_t) __builtin_va_arg(args, intptr_t);
            else
                value = __builtin_va_arg(args, int);
            uint64_t magnitude;
            if (value < 0) {
                emit(&out, '-');
                magnitude = (uint64_t)(-(value + 1)) + 1;
            } else {
                magnitude = (uint64_t)value;
            }
            emit_unsigned(&out, magnitude, 10);
            break;
        }
        case 'u':
        case 'x': {
            uint64_t value;
            if (length == LEN_LLONG)
                value = __builtin_va_arg(args, unsigned long long);
            else if (length == LEN_LONG)
                value = __builtin_va_arg(args, unsigned long);
            else if (length == LEN_SIZE)
                value = __builtin_va_arg(args, size_t);
            else
                value = __builtin_va_arg(args, unsigned int);
            emit_unsigned(&out, value, spec == 'x' ? 16 : 10);
            break;
        }
        default:
            emit(&out, '%');
            if (length == LEN_SIZE)
                emit(&out, 'z');
            else if (length == LEN_LONG)
                emit(&out, 'l');
            else if (length == LEN_LLONG) {
                emit(&out, 'l');
                emit(&out, 'l');
            }
            emit(&out, spec);
            break;
        }
    }

    if (capacity)
        buffer[out.length < capacity ? out.length : capacity - 1] = '\0';
    return out.length > INT32_MAX ? INT32_MAX : (int)out.length;
}

int ksnprintf(char *buffer, size_t capacity, const char *format, ...) {
    __builtin_va_list args;
    __builtin_va_start(args, format);
    int result = kvsnprintf(buffer, capacity, format, args);
    __builtin_va_end(args);
    return result;
}
