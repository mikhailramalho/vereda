// Summarised calls retain their distinct sites and their iteration values.
// RUN: --unwind 1 --witness - -m32 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: --unwind 1 --witness - -m64 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^\[INFO\] Summarised 1 array loop\(s\)$
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: value: "\\\\result == 1"[\s\S]*value: "\\\\result == 2"[\s\S]*value: "\\\\result == 3"[\s\S]*value: "\\\\result == 4"[\s\S]*value: "\\\\result == 5"[\s\S]*value: "\\\\result == 6"
// EXPECT-NOT: unwinding assertion
// EXPECT-NOT: no witness
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void reach_error(void);
#define PAIR() ((unsigned long)__VERIFIER_nondet_uchar() * 256 + __VERIFIER_nondet_uchar())
unsigned long a[3];
int main(void) {
  for (unsigned long i = 0; i < 3; ++i)
    a[i] = PAIR();
  if (a[0] == 258 && a[1] == 772 && a[2] == 1286)
    reach_error();
  return 0;
}
