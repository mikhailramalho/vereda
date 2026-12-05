// Stage tests: shared legacy VMware balloon register exchange.
struct balloon_result { unsigned long status, cx, dx, bx; };
#define balloon(command, data)                                                \
  ({                                                                         \
    struct balloon_result r;                                                 \
    __asm__ volatile("inl (%%dx)"                                             \
                     : "=a"(r.status), "=c"(r.cx), "=d"(r.dx), "=b"(r.bx)     \
                     : "0"(0x456c6d6fUL), "1"((unsigned long)(command)),       \
                       "2"(0x5670UL), "3"((unsigned long)(data))              \
                     : "memory");                                            \
    r;                                                                       \
  })
