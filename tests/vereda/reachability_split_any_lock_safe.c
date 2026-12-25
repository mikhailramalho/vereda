// A function reports whether any of two locks is held.
// RUN: -m32 --property unreach-call --incremental-bmc
// RUN: -m64 --property unreach-call --incremental-bmc
// EXPECT: exclude all error calls$
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int first = 1, second = 1;
static int held(void) {
  if (first == 2)
    return 1;
  if (second == 2)
    return 1;
  return 0;
}
static void check(int ok) {
  if (!ok)
    reach_error();
}
static void sleepy(void) { check(held() == 0); }
int main(void) {
  while (__VERIFIER_nondet_int()) {
    int a = __VERIFIER_nondet_int(), b = __VERIFIER_nondet_int();
    if (a)
      first = 2;
    second = 2;
    while (__VERIFIER_nondet_int())
      ;
    second = 1;
    if (a)
      first = 1;
    sleepy();
  }
  return 0;
}
