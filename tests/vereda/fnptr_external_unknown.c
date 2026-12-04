// External function pointers retain a bodyless, unconstrained alternative.
// RUN: --ub-pointer-check=false
// RUN: --multi-property
// EXPECT: no body for function __vereda_unknown_target
// EXPECT: ^VERIFICATION FAILED$
extern int (*callback)(int);
extern void __VERIFIER_assert(int);
int main(void) {
  int r = callback(1);
  __VERIFIER_assert(r == 0);
}
