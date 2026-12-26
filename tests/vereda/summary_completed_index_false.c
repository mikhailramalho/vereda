// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 1
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 1
// EXPECT: ^  FAILED +\[main\.assertion\.\d+\]  line \d+  reach_error$
// EXPECT-NOT: unwinding assertion
// EXPECT: ^VERIFICATION FAILED$
// Only a completed outer loop can reach the violation beyond the bound.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint() & 1023, i = 0;
  while (i <= n) {
    for (unsigned j = 0; j < 3; ++j)
      ++i;
    i -= 2;
  }
  if (i == 17)
    reach_error();
}
