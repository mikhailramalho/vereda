// RUN: -m32 --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: -m64 --k-induction --max-k-step 8 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// An allocation in the loop's own body lives until main returns: the header
// state of a later iteration holds the earlier ones' objects.
// EXPECT: k-induction with allocation in the loop or its calls
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned char state = 3;
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    unsigned char *buf = __builtin_alloca(4);
    unsigned i = __VERIFIER_nondet_uint() & 3;
    buf[i] = 3;
    state = buf[i];
    if (state != 3)
      reach_error();
  }
}
