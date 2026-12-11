// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Swapping the expected results makes reach_error reachable for either arm.
// Stores between the two pointer-choice loads must not obscure their offsets.
// The redundant branch assumptions keep phi ptr [@pa], [@pb] in the IR.
// Both pointees have the same base and offsets 8 and 12 on ILP32.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
extern void __VERIFIER_assume(int);
struct Signals { unsigned pad, a, b, c, d; short result; } s;
unsigned *pa = &s.b, *pb = &s.c;
unsigned read_min(void) {
  unsigned **q;
  if (*pa < *pb) {
    __VERIFIER_assume(*pa < *pb);
    q = &pa;
  } else {
    __VERIFIER_assume(*pa >= *pb);
    q = &pb;
  }
  return **q;
}
#define MIN read_min()
void step(void) {
  if (s.a * MIN < s.d) s.result = 4;
  else s.result = 7;
}
void property(void) {
  if (s.a * MIN < s.d ? s.result != 7 : s.result != 4) reach_error();
}
int main(void) {
  s.a = __VERIFIER_nondet_uint();
  s.b = __VERIFIER_nondet_uint();
  s.c = __VERIFIER_nondet_uint();
  s.d = __VERIFIER_nondet_uint();
  step();
  property();
  return 0;
}
