// The value a recursive call leaves is joined at the entry it re-enters.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int s;
static void r(int n) {
  if (s)
    reach_error();
  if (n > 0) {
    r(n - 1);
  }
  s = 0;
}
int main(void) {
  while (1)
    r(__VERIFIER_nondet_int());
}
