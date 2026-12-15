// RUN: --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp --invariant-witness %S/kinduction_marker_dead_safe.yml -m32
// RUN: --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp --invariant-witness %S/kinduction_marker_dead_safe.yml -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Imported witness entry 1 claim 1
#define LOOP while
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned w = __VERIFIER_nondet_uint(), i = 0;
  unsigned x = w & 255u;
  unsigned old = x;
  while (i < 100) {
    old = x;
    if (i % 5u == 2u && old != (w & 255u)) reach_error();
    x ^= 128u;
    w ^= 128u;
    old = x;
    ++i;
  }
  return 0;
}
