// RUN: -m32 --property termination --max-k-step 4
// RUN: -m64 --property termination --max-k-step 4
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: repeated loop-header state
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int *p = __builtin_alloca(sizeof(int));
  *p = __VERIFIER_nondet_int();
  while (*p <= 10)
    if (*p > 6)
      *p += 2;
}
