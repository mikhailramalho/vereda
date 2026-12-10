extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 20000001u)
    return 0;
  unsigned i = 0, j = 0;
  while (i < n) {
    i += 3;
    if (i & 1u)
      j += 3;
#ifdef CONDITIONAL_COUNTER_FALSE
    __VERIFIER_assert(i <= j);
#else
    __VERIFIER_assert(i / 2 <= j);
#endif
  }
}
