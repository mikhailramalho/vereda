// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 3 --no-summarize-array-loops --no-scalar-reachability
// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 3 --no-summarize-array-loops -DCASE=1 --no-scalar-reachability
// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 3 --no-summarize-array-loops -DCASE=2 --no-scalar-reachability
// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 3 --no-summarize-array-loops -DCASE=3 --no-scalar-reachability
// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 3 --no-summarize-array-loops -DCASE=4 --no-scalar-reachability
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION FAILED
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Retained constants, addresses, guards, copies and cells must not grant an
// arbitrarily long extension. These safe loops return to the bound schedule.
#include <stdlib.h>
#ifndef CASE
#define CASE 0
#endif
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned g, a[4];
struct S { unsigned v[4]; };
static struct S s, t;
int main(void) {
  unsigned c = __VERIFIER_nondet_uint() & 3u;
#if CASE == 0
  for (unsigned i = 0; i < 2000000000u; ++i) g = i;
  if (g != 1999999999u) reach_error();
#elif CASE == 1
  for (unsigned i = 0; i < 1000000u; ++i) {
    a[c] = 1; a[(c + 1u) & 3u] = 2;
  }
  if (a[c] != 1) reach_error();
#elif CASE == 2
  for (unsigned i = 0; i < 4; ++i) a[i] = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < 1000000u; ++i)
    if (a[c]) a[(c + 1u) & 3u] = 1;
  if (c > 3) reach_error();
#elif CASE == 3
  s.v[1] = __VERIFIER_nondet_uint();
  for (unsigned i = 0; i < 1000000u; ++i) { t = s; s = t; s.v[0] = 1; }
  if (s.v[0] != 1) reach_error();
#else
  unsigned *p = malloc(1000000u * sizeof(*p));
  if (!p) return 0;
  for (unsigned i = 0; i < 1000000u; ++i) p[i] = i;
  if (p[999999] != 999999) reach_error();
  free(p);
#endif
  return 0;
}
#ifdef VEREDA_NATIVE
unsigned __VERIFIER_nondet_uint(void) { return 3; }
void reach_error(void) { abort(); }
#endif
