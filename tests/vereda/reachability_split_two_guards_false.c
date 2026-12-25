// Both guards may hold.
// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 6
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 6
// EXPECT-NOT: exclude all error calls$
// EXPECT: ^VERIFICATION FAILED$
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
    if (__VERIFIER_nondet_int())
      b = 1;
    other();
  }
  return 0;
}
