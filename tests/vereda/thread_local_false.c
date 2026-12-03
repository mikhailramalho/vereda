// tl is 3 + n, which is 10 only when n is 7 (#760).
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

_Thread_local unsigned tl = 3;

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  tl += n;
  __VERIFIER_assert(tl != 10);
  return 0;
}
