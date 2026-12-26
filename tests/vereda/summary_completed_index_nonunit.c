// RUN: -m32 --property unreach-call --unwind 4
// RUN: -m64 --property unreach-call --unwind 4
// EXPECT: ^  FAILED +\[main\.assertion\.\d+\]  line \d+  reach_error$
// EXPECT: ^VERIFICATION FAILED$
// The inner loop advances twice. A unit-step summary would miss the
// overshoot for even bounds.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint() & 3, i = 0;
  while (i <= n) {
    for (unsigned j = 0; j < 2; ++j)
      ++i;
  }
  if (i != n + 1)
    reach_error();
}
