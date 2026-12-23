// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 5
// EXPECT: ^VERIFICATION FAILED$
// Iteration zero suggests delta two. A later iteration disagrees.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint() & 3u;
  unsigned a[4], total[1];
  total[0] = 5;
  for (unsigned i = 0; i < n; ++i)
    a[i] = i < 2 ? 2 : 3;
  for (unsigned i = 0; i < n; ++i)
    total[0] += a[i];
  if (total[0] != 5 + 2 * n)
    reach_error();
}
