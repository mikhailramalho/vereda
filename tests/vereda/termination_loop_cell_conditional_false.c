// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: repeated loop-header state
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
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
