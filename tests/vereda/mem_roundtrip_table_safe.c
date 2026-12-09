// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A table larger than eight entries keeps null, one-past, and integer entries.
#include <assert.h>
#include <stdint.h>
extern unsigned __VERIFIER_nondet_uint(void);
int g0 = 10;
int g1 = 11;
int g2 = 12;
int g3 = 13;
int g4 = 14;
int g5 = 15;
int g6 = 16;
int g7 = 17;
int g8 = 18;
int g9 = 19;
int g10 = 20;
int g11 = 21;
int g12 = 22;
int g13 = 23;
int g14 = 24;
int g15 = 25;
int g16 = 26;
int g17 = 27;
int g18 = 28;
int g19 = 29;
int g20 = 30;
int g21 = 31;
int g22 = 32;
int g23 = 33;
int g24 = 34;
int g25 = 35;
int g26 = 36;
int g27 = 37;
int g28 = 38;
int *tab[32] = {0, &g0 + 1, (int *)(uintptr_t)0x1234, &g0, &g1, &g2, &g3, &g4, &g5, &g6, &g7, &g8, &g9, &g10, &g11, &g12, &g13, &g14, &g15, &g16, &g17, &g18, &g19, &g20, &g21, &g22, &g23, &g24, &g25, &g26, &g27, &g28};
static void check(unsigned k) {
  uintptr_t a = (uintptr_t)tab[k];
  int *p = (int *)a;
  if (k == 0) assert(p == 0);
  else if (k == 1) assert(p - &g0 == 1);
  else if (k == 2) assert((uintptr_t)p == 0x1234);
  else assert(*p == (int)k + 7);
}
int main(void) {
#ifdef NATIVE_TEST
  for (unsigned k = 0; k < 32; ++k) check(k);
#else
  check(__VERIFIER_nondet_uint() & 31);
#endif
  return 0;
}
