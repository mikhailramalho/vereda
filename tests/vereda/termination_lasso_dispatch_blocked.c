// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: FALSE_TERMINATION
extern int __VERIFIER_nondet_int(void);
extern int service(void);
int main(void) {
  while (1) {
    int call = __VERIFIER_nondet_int();
    if (call < 0 || service())
      return 0;
  }
}
