// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7 --no-summarize-array-loops
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: a loop transition writing an object that may hold pointers
// EXPECT-NOT: Proved by k-induction
// A later callee writes pointer provenance into the same storage. The
// induction policy must reject the object even though the loop writes bytes.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
#ifdef NATIVE_TEST
int __VERIFIER_nondet_int(void) { static int n; return ++n < 20; }
void __VERIFIER_assume(int x) { while (!x) {} }
#endif

union storage { char s[sizeof(int *)]; int *p; };
__attribute__((noinline)) static void put_pointer(union storage *a, int *p) {
  a->p = p;
}
int main(void) {
  union storage a = {0};
  int counter = 2147483643;
  while (__VERIFIER_nondet_int()) {
    a.s[0] = 1;
    ++counter;
  }
  put_pointer(&a, &counter);
  return *a.p == 0;
}
