// RUN: -m32 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 --max-k-step 4 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT: repeated loop-header state
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int *p = __builtin_alloca(sizeof(int));
  *p = __VERIFIER_nondet_int();
  while (*p <= 10)
    if (*p > 6)
      *p += 2;
}
