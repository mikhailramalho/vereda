// RUN: --property unreach-call --k-induction
// EXPECT: ^VERIFICATION FAILED$
// x * x - x is 42 at 7, while the bound checked after it always holds.
extern void reach_error(void);
extern void abort(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
int main(void) {
  float x = __VERIFIER_nondet_uchar();
  float y = x * x - x;
  if (!(y != 42.0f)) {
    reach_error();
    abort();
  }
  if (!(y >= -0.5f)) {
    reach_error();
    abort();
  }
  return 0;
}
