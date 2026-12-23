// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 5
// EXPECT: ^VERIFICATION FAILED$
// A constant delta does not license dropping a check along the way.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint() & 3u;
  unsigned total[1];
  total[0] = 0;
  for (unsigned i = 0; i < n; ++i) {
    total[0] += 4;
    if (total[0] == 8)
      reach_error();
  }
  if (total[0] != n * 4)
    reach_error();
}
