// RUN: -m32 --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// The callee's buffer is filled by a function that takes its address and
// keeps nothing of it.
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned char __VERIFIER_nondet_uchar(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char state = 2;
static void encode(unsigned char *buf, unsigned char v) {
  buf[0] = v & 1;
  buf[1] = 2;
}
void step(void) {
  unsigned char buf[2];
  encode(buf, __VERIFIER_nondet_uchar());
  state = buf[0] + buf[1];
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    step();
    if (state != 2 && state != 3)
      reach_error();
  }
}
