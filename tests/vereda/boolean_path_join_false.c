// RUN: --unwind 1
// RUN: --max-k-step 1
// EXPECT: ^VERIFICATION FAILED$
// Conflicting facts on siblings must not survive their join.
extern _Bool __VERIFIER_nondet_bool(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

int main(void) {
  _Bool p = __VERIFIER_nondet_bool();
  if (__VERIFIER_nondet_bool())
    __VERIFIER_assume(p);
  else
    __VERIFIER_assume(!p);
  __VERIFIER_assert(p);
}
