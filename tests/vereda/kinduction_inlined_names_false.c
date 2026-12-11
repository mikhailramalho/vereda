// The inductive step inlines a loop function called twice. Its checks,
// trace steps, loop numbers and witness waypoints still name the callee,
// and main's own assertion, before it in the file, does not shift the
// callee's property ids.
// RUN: --k-induction --max-k-step 8 --witness -
// EXPECT: Solving inductive step
// EXPECT: unwinding assertion loop 0 function helper line 25
// EXPECT: State \d+ file .* line 23 function helper
// EXPECT: FAILED +\[helper\.assertion\.2\]  line 28  reach_error
// EXPECT: function: "helper"
// EXPECT-NOT: function: "main"
// EXPECT-NOT: loop 1 function
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
extern void reach_error(void);
int helper(int lim);
int main(void) {
  int a = helper(100);
  __VERIFIER_assert(a >= 0);
  return helper(3);
}
int helper(int lim) {
  int i = 0;
  while (__VERIFIER_nondet_int()) {
    i++;
    if (i > lim)
      reach_error();
    if (i >= 100)
      break;
  }
  return i;
}
