// RUN: --k-induction --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: call through a pointer to no function of the program at file .*reach_no_target.c
// EXPECT: No reachable error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void (*callback)(void);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  while (__VERIFIER_nondet_int()) {
    callback();
    if (__VERIFIER_nondet_int())
      __builtin_trap();
  }
}
