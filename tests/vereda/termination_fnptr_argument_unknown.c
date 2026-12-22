// RUN: -DCASE=1 --termination --prune-const-writes
// RUN: -DCASE=2 --termination --prune-const-writes
// RUN: -DCASE=3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: call to __vereda_unknown_target
// A function pointer parameter that may hold something else than a function
// passed by a direct call keeps the unknown target, which termination
// refuses: a pointer the environment gave, a null one, or any pointer when
// the function's own address is taken, as its callers are then not known
// (#1369).
extern int __VERIFIER_nondet_int(void);
extern void (*given)(unsigned);
static void skip(unsigned n) { (void)n; }
static void run(void (*f)(unsigned), unsigned n) { f(n); }
int main(void) {
  int n = __VERIFIER_nondet_int();
#if CASE == 1
  run(n ? skip : given, 1);
#elif CASE == 2
  if (n)
    run(n > 7 ? skip : 0, 1);
#else
  void (*volatile r)(void (*)(unsigned), unsigned) = run;
  r(skip, 1);
#endif
  run(skip, 1);
  return 0;
}
