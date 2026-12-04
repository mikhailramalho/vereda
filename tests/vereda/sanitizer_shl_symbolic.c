// RUN: --overflow-check --ub-shift-check --multi-property
// EXPECT: FAILED +\[main\.arithmetic-overflow\.1\]  line 11  arithmetic overflow on shl$
// EXPECT-NOT: FAILED +\[main\.shift-undefined-behavior
// EXPECT: ^VERIFICATION FAILED$
// An exponent in [0, 31] can overflow 1 << s but never shifts out of range.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int s = __VERIFIER_nondet_int();
  if (s < 0 || s > 31)
    return 0;
  int x = 1 << s;
  return x;
}
