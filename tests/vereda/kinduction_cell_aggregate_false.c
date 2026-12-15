// An overlapping byte write must refute the proposed counter equality.
// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_error(void);
void reach_error(void) { __VERIFIER_error(); }
struct Counters { unsigned x, y; };
struct Counters counters;
__attribute__((noinline)) void advance(struct Counters *p) {
  ++p->x;
  ++p->y;
}
int main(void) {
  counters.x = counters.y = 0;
  while (__VERIFIER_nondet_int()) {
    if (__VERIFIER_nondet_int() && counters.x != counters.y) reach_error();
    advance(&counters);
    if (__VERIFIER_nondet_int())
      ((unsigned char *)&counters.y)[0] ^= 1;
  }
  return 0;
}
