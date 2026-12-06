// RUN: -m32 --max-k-step 8 --property termination
// RUN: -m64 --max-k-step 8 --property termination
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// The existing model's volatile read already prevents an arbitrary-iteration
// summary on main. Stream hooks must not be ignored to bypass buffer effects.
#include <stdio.h>
extern unsigned __VERIFIER_nondet_uint(void);

__attribute__((noinline, optnone))
static int emit(const char *text, FILE *stream) {
  return fputs(text, stream);
}

int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), total = 0;
  for (unsigned i = 0; i < n; ++i) {
    (void)emit("xy", stdout);
    int a[4] = {1, 2, 0, 3};
    unsigned j = 0;
    while (a[j & 3])
      ++j;
    total += j;
  }
  return total;
}
