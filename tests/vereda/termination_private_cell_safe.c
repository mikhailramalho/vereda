// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^TRUE$
// EXPECT-NOT: ^UNKNOWN$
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
