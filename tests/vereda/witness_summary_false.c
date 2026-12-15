// A witness request must retain the nondeterministic array summary.
// RUN: --unwind 1 --property unreach-call --witness - -m32
// RUN: --unwind 1 --property unreach-call --witness - -m64
// EXPECT: ^\[INFO\] Summarised 1 array loop\(s\)$
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion
// EXPECT-NOT: no witness
// EXPECT: value: "\\\\result == 11"[\s\S]*value: "\\\\result == 22"[\s\S]*value: "\\\\result == 33"[\s\S]*value: "\\\\result == 44"
extern long __VERIFIER_nondet_long(void);
extern void reach_error(void);
long a[4];
int main(void) {
  for (unsigned long i = 0; i < 4; ++i)
    a[i] = __VERIFIER_nondet_long();
  if (a[0] == 11 && a[1] == 22 && a[2] == 33 && a[3] == 44)
    reach_error();
  return 0;
}
