// Fresh inputs consume growth allowance. The finite store loop must
// still reach the error after extending the scheduled bound.
// RUN: --no-summarize-array-loops
// EXPECT: Checking bound k = 1$
// EXPECT: ^VERIFICATION FAILED$
extern void __VERIFIER_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
unsigned slots[64];
int main(void) {
  unsigned count = 0;
  while (count < 200) {
    slots[count % 64] = __VERIFIER_nondet_uint();
    ++count;
  }
  __VERIFIER_error();
}
