// MinGW lacks this MSVC intrinsic. Not used when building with Visual Studio.
#pragma once
#include <intrin.h>
static inline unsigned char _InterlockedCompareExchange128(
    volatile long long* destination, long long high, long long low,
    long long* comparand) {
  unsigned char done;
  __asm__ __volatile__("lock cmpxchg16b %1; setz %0"
                       : "=q"(done), "+m"(*(volatile __int128*)destination),
                         "+a"(comparand[0]), "+d"(comparand[1])
                       : "b"(low), "c"(high)
                       : "cc", "memory");
  return done;
}
