// RUN: -m32 --max-k-step 2
// RUN: -m64 --max-k-step 2
// EXPECT: ^VERIFICATION UNKNOWN\b
// EXPECT-NOT: Explicit-state search exhausted
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_error(void);
int main(void) {
  for (;;) { int x = __VERIFIER_nondet_int(); if (x == 7) continue; }
}
