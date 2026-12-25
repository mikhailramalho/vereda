// Two guards in two functions never hold together.
// RUN: -m32 --property unreach-call --incremental-bmc
// RUN: -m64 --property unreach-call --incremental-bmc
// EXPECT: exclude all error calls$
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int a, b;
static void bad(void) { reach_error(); }
static void leaf(void) {
  if (b == 1)
    bad();
}
static void other(void) {
  if (a == 1)
    leaf();
}
int main(void) {
  while (__VERIFIER_nondet_int()) {
    a = 0;
    b = 0;
    if (__VERIFIER_nondet_int())
      a = 1;
    else
      b = 1;
    other();
  }
  return 0;
}
