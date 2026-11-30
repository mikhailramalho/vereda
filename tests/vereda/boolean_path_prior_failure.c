// RUN: --unwind 1
// EXPECT: ^VERIFICATION FAILED$
// Learning a later Boolean assumption must not erase an earlier failure.
extern _Bool __VERIFIER_nondet_bool(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

int main(void) {
  _Bool p = __VERIFIER_nondet_bool();
  __VERIFIER_assert(!p);
  __VERIFIER_assume(p);
  __VERIFIER_assert(p);
}
