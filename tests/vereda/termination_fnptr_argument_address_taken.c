// RUN: --property termination
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The address of run is taken, so the loader does not know all its callers
// and keeps the unknown target in it. Every call passes skip, so no run
// reaches that target.
static void skip(unsigned n) { (void)n; }
static void run(void (*f)(unsigned), unsigned n) { f(n); }
int main(void) {
  void (*volatile r)(void (*)(unsigned), unsigned) = run;
  r(skip, 1);
  run(skip, 1);
  return 0;
}
