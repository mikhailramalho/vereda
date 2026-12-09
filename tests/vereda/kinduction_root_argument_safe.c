// RUN: -m32 --k-induction --max-k-step 3 --entry walk
// RUN: -m64 --k-induction --max-k-step 3 --entry walk
// A pointer phi rooted in an argument of the entry function (#376).
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int walk(char *a) {
  char *p = a;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(p == a || p == a + 1);
    p = p == a ? a + 1 : a;
  }
  return 0;
}
int main(void) { char a[2]; return walk(a); }
