// RUN: -m32 --std c99 --k-induction --max-k-step 3
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// An old-style nondet call must preserve the interval of the global flag.
extern int __VERIFIER_nondet_int();
extern void __VERIFIER_assert(int);
int flag;
int bad;
void step(void) {
  if (flag == 0)
    flag = 1;
  else if (flag == 1)
    flag = 0;
}
int main(void) {
  while (__VERIFIER_nondet_int()) {
    step();
    __VERIFIER_nondet_int();
    if (flag < 0 || flag > 1)
      bad = 1;
    if (__VERIFIER_nondet_int())
      __VERIFIER_assert(bad == 0);
  }
  return 0;
}
