// RUN: --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp --invariant-witness %S/kinduction_marker_all_false.yml --overflow-check -m32
// RUN: --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp --invariant-witness %S/kinduction_marker_all_false.yml --overflow-check -m64
// RUN: --k-induction --max-k-step 3 --invariant-witness %S/kinduction_marker_all_false.yml --overflow-check --property all -DALL_CHECKS -m32
// RUN: --k-induction --max-k-step 3 --invariant-witness %S/kinduction_marker_all_false.yml --overflow-check --property all -DALL_CHECKS -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Imported witness entry 1 claim 1
#define LOOP while
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned w = __VERIFIER_nondet_uint(), i = 0;
  unsigned x = w & 255u;
  while (i < 100) {
#ifdef ALL_CHECKS
    __VERIFIER_assert(i % 5u != 2u || x == (w & 255u));
#else
    if (i % 5u == 2u && x != (w & 255u)) reach_error();
#endif
    x = (x + 1u) & 255u;
    w ^= 128u;
    ++i;
  }
  return 0;
}
