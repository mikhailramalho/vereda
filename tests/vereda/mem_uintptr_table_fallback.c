// A symbolic table entry still needs the exposed-object range search.
// RUN: --unwind 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdint.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
int a = 11, b = 22;
int main(void) {
  uintptr_t raw = __VERIFIER_nondet_ulong();
  uintptr_t tab[4] = {(uintptr_t)&a, raw, (uintptr_t)&a, raw};
  // Capture the arbitrary entry before constraining it: its range conversion
  // must still find b, rather than treating every entry as a stored base.
  __VERIFIER_assume(raw == (uintptr_t)&b);
  unsigned first = __VERIFIER_nondet_uint() % 4;
  int before = *(int *)tab[first];
  if (before != ((first & 1) ? b : a)) reach_error();
  unsigned changed = __VERIFIER_nondet_uint() % 4;
  tab[changed] = raw;
  unsigned i = __VERIFIER_nondet_uint() % 4;
  int v = *(int *)tab[i];
  if (v != ((i == changed || (i & 1)) ? b : a)) reach_error();
  return 0;
}
