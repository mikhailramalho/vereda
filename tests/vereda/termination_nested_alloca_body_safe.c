// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FALSE
extern int __VERIFIER_nondet_int(void);
#ifdef SANITIZER_TEST
int __VERIFIER_nondet_int(void) { return 7; }
#endif
int main(void) {
  int x = __VERIFIER_nondet_int(), y = __VERIFIER_nondet_int();
  while (x == y && x > 0) {
    int *xr = __builtin_alloca(sizeof(int));
    int *yr = __builtin_alloca(sizeof(int));
    int *count = __builtin_alloca(sizeof(int));
    *xr = x;
    *yr = y;
    *count = 0;
    while (*yr > 0) {
      --*xr;
      --*yr;
      ++*count;
    }
    x = *xr;
    y = *yr;
  }
  return 0;
}
// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
