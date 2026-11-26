#include <stddef.h>
/* No C startup/newlib/syscalls; all mutable driver state is initialized in Init. */
void *memset(void *dst,int value,size_t n)
{unsigned char *d=dst;while(n--)*d++=(unsigned char)value;return dst;}
void *memcpy(void *dst,const void *src,size_t n)
{unsigned char *d=dst;const unsigned char *s=src;while(n--)*d++=*s++;return dst;}
