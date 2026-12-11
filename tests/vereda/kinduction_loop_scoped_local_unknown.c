// RUN: --property unreach-call -m32 --k-induction --max-k-step 8
// RUN: --property unreach-call -m64 --k-induction --max-k-step 8
// A local of the loop's body block is one object of main's frame whose life
// starts and ends in every iteration; it belongs to the header state, and the
// step still refuses it.
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char state = 3;
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    unsigned char buf[4] = {1, 1, 1, 1};
    unsigned i = __VERIFIER_nondet_uint() & 3;
    buf[i] = 2;
    state = buf[i] + buf[(i + 1) & 3];
    if (state != 3)
      reach_error();
  }
}
