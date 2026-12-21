extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n >= 2 && n <= 100000);
  unsigned x = 0, z = 17;
  while (x < n) {
#ifdef REVERSED_THRESHOLD
    if (x < 17) ++z;
#else
    if (x >= 17) ++z;
#endif
    ++x;
  }
  if (z != (n < 17 ? 17 : n)) reach_error();
  return 0;
}
#ifdef VEREDA_NATIVE
#include <stdlib.h>
unsigned __VERIFIER_nondet_uint(void) { return 47; }
void __VERIFIER_assume(int c) { if (!c) exit(0); }
void reach_error(void) { abort(); }
#endif
