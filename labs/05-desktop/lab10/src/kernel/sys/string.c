#include <stddef.h>

void *memcpy(void *dest, const void *src, size_t len)
{
    unsigned char *to = dest;
    const unsigned char *from = src;
    while (len--) *to++ = *from++;
    return dest;
}
