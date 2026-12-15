// RUN: --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp --invariant-witness %S/kinduction_marker_wide_false.yml -m32
// RUN: --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp --invariant-witness %S/kinduction_marker_wide_false.yml -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Imported witness entry 1 claim 1
#define LOOP while
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }
int main(void) {
  unsigned w = __VERIFIER_nondet_uint(), i = 0;
  unsigned char x = w & 255u;
  while (i < 100) {
    if (i % 5u == 2u && x != (w & 255u)) reach_error();
    x = (x + 1u) & 255u;
    w ^= 128u;
    ++i;
  }
  return 0;
}
