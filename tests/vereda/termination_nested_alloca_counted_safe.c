// RUN: -m32 --property termination --max-k-step 2
// RUN: -m64 --property termination --max-k-step 2
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE
// SCEV counts the inner loop, so it needs no ranking of its own.
extern int __VERIFIER_nondet_int(void);
#ifdef SANITIZER_TEST
int __VERIFIER_nondet_int(void) { return 7; }
#endif
int main(void) {
  int k = __VERIFIER_nondet_int();
  while (k > 0) {
    int *c = __builtin_alloca(sizeof(int));
    for (*c = 0; *c != 10; ++*c)
      ;
    k = k - *c;
  }
  return 0;
}
// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
