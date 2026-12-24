// RUN: -m32 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// The second claim holds, but it contains the negation of the first, which
// fails at 42. Refuting one alternative must not hide another it shares.
extern void reach_error(void);
extern void abort(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
int main(void) {
  float x = __VERIFIER_nondet_uchar();
  float y = x * 0.5f;
  if (!(y != 21.0f)) {
    reach_error();
    abort();
  }
  if (!(y - x <= 0.0f)) {
    reach_error();
    abort();
  }
  return 0;
}
