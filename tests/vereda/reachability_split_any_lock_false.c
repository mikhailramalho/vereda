// The first lock may stay held.
// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 6
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 6
// EXPECT-NOT: exclude all error calls$
// EXPECT: ^VERIFICATION FAILED$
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
    if (b)
      first = 1;
    sleepy();
  }
  return 0;
}
