// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7 --no-summarize-array-loops
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: a loop transition writing an object that may hold pointers
// EXPECT-NOT: Proved by k-induction
// The difference reaches inttoptr through an integer return. Treating that
// use as non-exposing would admit aliases outside the checked use graph.
char * volatile escaped;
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
int main(void) {
  char s[4] = {0};
  int counter = 2147483643;
  while (__VERIFIER_nondet_int()) {
    s[0] = 1;
    ++counter;
  }
  long n = distance(s);
  escaped = (char *)(unsigned long)n;
  return s[0] != 1;
}
