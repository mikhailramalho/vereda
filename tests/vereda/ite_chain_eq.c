// RUN: --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A volatile state takes only 0, 1, 2, or 3; its nested constant choices fold
// the impossible comparison with 4 before the walker reaches the assertion.
extern _Bool __VERIFIER_nondet_bool(void);
extern void __VERIFIER_assert(int);

__attribute__((noinline)) static void check_state(unsigned state) {
  if (state == 4)
    __VERIFIER_assert(0);
}

int main(void) {
  volatile unsigned state = 0;
  if (__VERIFIER_nondet_bool())
    state = 1;
  if (__VERIFIER_nondet_bool())
    state = 2;
  if (__VERIFIER_nondet_bool())
    state = 3;
  check_state(state);
}
