// RUN: -m32 --k-induction --property unreach-call --max-k-step 4 --witness -
// RUN: -m64 --k-induction --property unreach-call --max-k-step 4 --witness -
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    if (x == 2)
      reach_error();
    x = 3 * x + 2;
  }
  return 0;
}
