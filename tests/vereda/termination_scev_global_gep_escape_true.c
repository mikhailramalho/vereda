// RUN: --property-file %S/properties/termination.prp --unwind 3
// RUN: --property-file %S/properties/termination.prp --unwind 3 -DESCAPE=1
// RUN: --property-file %S/properties/termination.prp --unwind 3 -DESCAPE=2
// RUN: --property-file %S/properties/termination.prp --unwind 3 -DESCAPE=3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// The constant GEP escapes after the counted loop. Its scalar stores
// have a resolved destination even when the address is captured.
extern unsigned __VERIFIER_nondet_uint(void);
unsigned a[4];
unsigned *volatile saved;
#include <stdint.h>
volatile uintptr_t saved_bits;

__attribute__((noinline, optnone)) unsigned *returned(void) {
  return &a[3];
}

__attribute__((noinline, optnone)) void capture(unsigned *p) {
  saved = p;
}

static unsigned find(const int *p) {
  unsigned j = 0;
  while (p[j])
    j++;
  return j;
}

int main(void) {
  int p[4] = {1, 2, 0, 3};
  unsigned n = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < n; i++)
    a[i % 4] = find(p);
#if ESCAPE == 1
  saved = returned();
#elif ESCAPE == 2
  capture(&a[3]);
#elif ESCAPE == 3
  saved_bits = (uintptr_t)&a[3];
#else
  saved = &a[3];
#endif
  return a[3] + find(p);
}
