// Both functions have a loop 0; increasing bounds must identify each one.
// RUN: --incremental-bmc --max-k-step 5
// EXPECT: ^\[INFO\] Bound 1 too small: unwinding assertion loop 0 function first line 11$
// EXPECT: ^\[INFO\] Bound 2 too small: unwinding assertion loop 0 function second line 17$
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void __VERIFIER_assert(int); extern unsigned __VERIFIER_nondet_uint(void);

int first(void) {
  int s = 0;
  __VERIFIER_assert(s == 0); unsigned u = __VERIFIER_nondet_uint();
  for (int i = 0; i < 2 && i <= u; ++i)
    { __VERIFIER_assert(u * u != 2); s += i; } // an open check prevents folding
  return u ? s : 1;
}
int second(void) {
  int s = 0; unsigned u = __VERIFIER_nondet_uint();
  for (int i = 0; i < 4; ++i)
    { __VERIFIER_assert(u * u != 2); s += i; } // an open check prevents folding
  return s;
}
int main(void) {
  __VERIFIER_assert(first() == 1);
  __VERIFIER_assert(second() == 6);
  return 0;
}
