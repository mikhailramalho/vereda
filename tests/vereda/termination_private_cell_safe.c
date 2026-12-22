// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
extern int __VERIFIER_nondet_int(void);
#ifdef SANITIZER_TEST
int __VERIFIER_nondet_int(void) { return 100; }
#endif
int main(void) {
  int *cell = __builtin_alloca(sizeof(int));
  cell[0] = __VERIFIER_nondet_int();
  while (cell[0] > 0)
    --cell[0];
  return 0;
}
