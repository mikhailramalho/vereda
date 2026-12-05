// External function pointers retain a bodyless, unconstrained alternative.
// RUN: --ub-pointer-check=false
// RUN: --multi-property
// EXPECT: call through a pointer to no function of the program at
// EXPECT: ^VERIFICATION FAILED$
extern int (*callback)(int);
extern void __VERIFIER_assert(int);
int main(void) {
  int r = callback(1);
  __VERIFIER_assert(r == 0);
}
