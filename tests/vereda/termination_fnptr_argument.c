// RUN: -m32 --termination --prune-const-writes
// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A function pointer parameter of a function that only direct calls run
// holds what those calls pass: here count or skip, through two calls and a
// choice, so the call through it needs no unknown target (#1369).
extern int __VERIFIER_nondet_int(void);
static void count(unsigned n) {
  for (unsigned i = 0; i < n; i++) {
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
  twice(n > 7 ? count : skip, (unsigned)n);
  run(skip, 1);
  return 0;
}
