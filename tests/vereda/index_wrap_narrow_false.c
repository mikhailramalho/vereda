// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated.*pointer arithmetic overflow
// A 16-bit index times a 128 KiB element wraps modulo 2^32 to offset 0 (C17 6.5.6p8).
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
struct Big { char b[0x20000]; };
static struct Big g[2];
int main(void) {
  unsigned short i = __VERIFIER_nondet_uint() ? 0x8000 : 0;
  __VERIFIER_assert(g[i].b[1] == 0);
}
