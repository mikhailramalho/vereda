// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// As termination_fnptr_argument, but one of the functions passed does not
// terminate, so no proof may come of the calls now direct (#1369).
extern int __VERIFIER_nondet_int(void);
static void spin(unsigned n) {
  while (n) {
  }
}
static void skip(unsigned n) { (void)n; }
static void run(void (*f)(unsigned), unsigned n) { f(n); }
static void twice(void (*f)(unsigned), unsigned n) {
  run(f, n);
  run(f, n);
}
int main(void) {
  int n = __VERIFIER_nondet_int();
  twice(n > 7 ? spin : skip, 1);
  run(skip, 1);
  return 0;
}
