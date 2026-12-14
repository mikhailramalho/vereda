// RUN: -m32 --k-induction --max-k-step 1
// RUN: -m64 --k-induction --max-k-step 1
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The PHIs refer to each other. Either incoming address is possible.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int x = __VERIFIER_nondet_int(), y = __VERIFIER_nondet_int();
  int *p = &x, *q = &y;
  while (__VERIFIER_nondet_int()) {
    int *tmp = p;
    p = q;
    q = tmp;
    __VERIFIER_assert(*p == x || *p == y);
  }
}
