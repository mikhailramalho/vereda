// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: repeated loop-header state
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
#ifdef SANITIZER_TEST
int __VERIFIER_nondet_int(void) { return 0; }
#endif
void drain(unsigned *p) {
  while (*p > 0) {
    if (__VERIFIER_nondet_int())
      --*p;
  }
}
int main(void) {
  unsigned a[2] = {7, 100};
  drain(&a[1]);
  return 0;
}
