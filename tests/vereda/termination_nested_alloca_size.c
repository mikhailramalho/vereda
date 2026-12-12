// RUN: -m32 --property termination --max-k-step 2
// RUN: -m64 --property termination --max-k-step 2
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
// The counter's access is wider than its 1-byte object: undefined behaviour
// the termination proof must not assume away by promoting the cell.
extern int __VERIFIER_nondet_int(void);
extern long __VERIFIER_nondet_long(void);
#ifdef SANITIZER_TEST
int __VERIFIER_nondet_int(void) { return 7; }
long __VERIFIER_nondet_long(void) { return 3; }
#endif
int main(void) {
  int k = __VERIFIER_nondet_int();
  while (k > 0) {
    long *c = __builtin_alloca(1);
    *c = __VERIFIER_nondet_long();
    while (*c > 0) --*c;
    k = k + (int)*c - 1;
  }
  return 0;
}
