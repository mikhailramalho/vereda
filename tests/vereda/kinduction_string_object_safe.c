// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7 --no-summarize-array-loops
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// The post-loop call keeps the local object live without putting the loop
// in the separate mapped-callee-root policy. Both callee writes and the
// returned pointer difference must be admitted by holdsNoPointers.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
#ifdef NATIVE_TEST
int __VERIFIER_nondet_int(void) { static int n; return ++n < 20; }
void __VERIFIER_assume(int x) { while (!x) {} }
#endif

__attribute__((noinline)) static char *touch(char *s, unsigned i) {
  s[i] = 1;
  return s + i;
}
__attribute__((noinline)) static long distance(char *s) {
  return touch(s, 1) - s;
}
__attribute__((noinline)) static int is_one(long n) { return n == 1; }
int main(void) {
  char s[4] = {0};
  int counter = 0;
  while (__VERIFIER_nondet_int()) {
    s[0] = 1;
    counter = __VERIFIER_nondet_int();
    __VERIFIER_assume(counter >= 0 && counter <= 10);
    counter *= counter;
  }
  long n = distance(s);
  __VERIFIER_assume(is_one(n));
  return s[0] != 1;
}
