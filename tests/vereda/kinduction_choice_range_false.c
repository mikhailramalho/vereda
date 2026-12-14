// Literal updates share a back edge with a stuttering transition.
// The alarm state requires level 2. A scalar range alone allows (1, 1).
// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// EXPECT: Base-prefix candidate checking time:
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_error(void);
void reach_error(void) { __VERIFIER_error(); }

static int level, alarm;

int main(void) {
  while (__VERIFIER_nondet_int()) {
    int event = __VERIFIER_nondet_int();
    if (event == 0 && alarm && level != 2)
      reach_error();
    if (event == 1) {
      level = 1;
      alarm = 0;
    } else if (event == 2) {
      level = 1;
      alarm = 1;
    } else if (event == 3) {
      level = 2;
      alarm = 0;
    }
  }
  return 0;
}
