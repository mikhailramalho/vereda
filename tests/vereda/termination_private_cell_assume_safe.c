// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^TRUE$
// EXPECT-NOT: ^UNKNOWN$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
#ifdef SANITIZER_TEST
unsigned __VERIFIER_nondet_uint(void) { return 100; }
void __VERIFIER_assume(int condition) { if (!condition) __builtin_trap(); }
#endif
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume((n & 1u) == 0);
  unsigned *cell = __builtin_alloca(sizeof(unsigned));
  *cell = 0;
  while (*cell != n)
    *cell += 2;
  return 0;
}
// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict FAILED
