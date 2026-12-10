#pragma once
#include <stdint.h>
#if __SIZEOF_LONG__ == 8
#define __PRI64 "l"
#else
#define __PRI64 "ll"
#endif
#define PRId64 __PRI64 "d"
#define PRIu64 __PRI64 "u"
#define PRIx64 __PRI64 "x"
#define PRId32 "d"
#define PRIu32 "u"
#define PRIx32 "x"
#if __SIZEOF_POINTER__ == 8
#define PRIxPTR "lx"
#define PRIuPTR "lu"
#else
#define PRIxPTR "x"
#define PRIuPTR "u"
#endif
