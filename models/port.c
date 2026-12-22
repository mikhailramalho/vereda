// A port supplies arbitrary bytes. Output consumes bytes without changing
// the source. Step by one transfer so count * width cannot wrap to zero.
extern char __VERIFIER_nondet_char(void);

#define PORT_IO(suffix, width) \
  void ins##suffix(unsigned short port, void *buffer, unsigned long count) { \
    unsigned char *p = buffer; \
    for (unsigned long i = 0; i < count; ++i) { \
      *p++ = __VERIFIER_nondet_char(); \
      if (width >= 2) *p++ = __VERIFIER_nondet_char(); \
      if (width == 4) { \
        *p++ = __VERIFIER_nondet_char(); \
        *p++ = __VERIFIER_nondet_char(); \
      } \
    } \
  } \
  void outs##suffix(unsigned short port, const void *buffer, unsigned long count) { \
    const volatile unsigned char *p = buffer; \
    for (unsigned long i = 0; i < count; ++i) { \
      (void)*p++; \
      if (width >= 2) (void)*p++; \
      if (width == 4) { (void)*p++; (void)*p++; } \
    } \
  }

PORT_IO(b, 1)
PORT_IO(w, 2)
PORT_IO(l, 4)
