// RUN: -m32 --property unreach-call --incremental-bmc --k-induction
// RUN: -m64 --property unreach-call --incremental-bmc --k-induction
// EXPECT: Inductive step k = 1 holds
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A completed setup loop should not delay the first induction query.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

static unsigned setup(unsigned x) {
  for (unsigned i = 0; i < 8; ++i)
    x ^= x << 1;
  return x;
}

int main(void) {
  unsigned s = setup(__VERIFIER_nondet_uint());
  unsigned a = 0, b = 0;
  for (unsigned i = 0; i < 1000; ++i) {
    if (!__VERIFIER_nondet_uint())
      break;
    unsigned t = __VERIFIER_nondet_uint() ^ s;
    if (i < 3)
      t = 0;
    b += 2 * a * t + t * t;
    a += t;
    if (b != a * a)
      reach_error();
  }
}
