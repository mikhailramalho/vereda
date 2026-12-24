// RUN: -DCASE=1 --property termination
// RUN: -DCASE=2 --property termination
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: call to __vereda_unknown_target
// A function pointer parameter that may hold something else than a function
// passed by a direct call keeps the unknown target, which termination
// refuses where a run reaches it: a pointer the environment gave, or a null
// one (#1369).
extern int __VERIFIER_nondet_int(void);
extern void (*given)(unsigned);
static void skip(unsigned n) { (void)n; }
static void run(void (*f)(unsigned), unsigned n) { f(n); }
int main(void) {
  int n = __VERIFIER_nondet_int();
#if CASE == 1
  run(n ? skip : given, 1);
#else
  if (n)
    run(n > 7 ? skip : 0, 1);
#endif
  run(skip, 1);
  return 0;
}
