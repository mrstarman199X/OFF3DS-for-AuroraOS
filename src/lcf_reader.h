/* Shared bounded LCF reader helpers used by the map and battle loaders. */
#ifndef OFF_LCF_READER_H
#define OFF_LCF_READER_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static inline int off_lcf_read_var(const unsigned char *data, size_t end,
                                   size_t *position, uint32_t *out) {
    uint32_t value = 0;
    unsigned int count = 0;
    unsigned char byte;

    do {
        if (*position >= end || count++ >= 5) return 0;
        byte = data[(*position)++];
        value = (value << 7) | (uint32_t)(byte & 0x7f);
    } while (byte & 0x80);

    *out = value;
    return 1;
}

static inline int off_lcf_field_next(const unsigned char *data, size_t end,
                                     size_t *position, uint32_t *id,
                                     size_t *value, size_t *length) {
    uint32_t size;

    if (!off_lcf_read_var(data, end, position, id)) return 0;
    if (*id == 0) return 2;
    if (!off_lcf_read_var(data, end, position, &size) ||
        size > end - *position) return 0;

    *value = *position;
    *length = (size_t)size;
    *position += size;
    return 1;
}

static inline int off_lcf_field_int(const unsigned char *data, size_t offset,
                                    size_t length, int *out) {
    uint32_t value;
    size_t position = offset;

    if (!length || !off_lcf_read_var(data, offset + length, &position, &value))
        return 0;
    *out = (int)value;
    return 1;
}

static inline uint32_t off_lcf_field_bits(const unsigned char *data,
                                          size_t offset, size_t length) {
    uint32_t value = 0;
    size_t i, count = length < 4 ? length : 4;

    for (i = 0; i < count; ++i)
        value |= (uint32_t)data[offset + i] << (8u * i);
    return value;
}

static inline void off_lcf_field_string(const unsigned char *data,
                                        size_t offset, size_t length,
                                        char *out, size_t capacity) {
    size_t count;

    if (!out || !capacity) return;
    count = length < capacity - 1 ? length : capacity - 1;
    if (count) memcpy(out, data + offset, count);
    out[count] = '\0';
}

#endif
