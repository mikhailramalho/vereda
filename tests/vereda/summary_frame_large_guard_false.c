// RUN: -m32 --unwind 810
// RUN: -m64 --unwind 810
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A long prefix alone should not disqualify a valid frame proof.
// The final check must still see the summarised writes.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
__attribute__((noinline)) static void set(unsigned *p, unsigned i) {
  if (i & 1) p[i] = i;
}
int main(void) {
  unsigned char x = 0;
  for (unsigned j = 0; j < 800; ++j)
    x = (x ^ (x << 1)) ^ (x >> 3) ^ __VERIFIER_nondet_uint();
  if (!x) return 0;
  unsigned *p = calloc(12, sizeof *p);
  if (!p) return 0;
  for (unsigned i = 0; i < 12; ++i)
    set(p, i);
  if (p[11] == 11) reach_error();
  free(p);
}
