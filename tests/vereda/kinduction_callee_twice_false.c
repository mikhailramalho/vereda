// RUN: -m32 --k-induction --max-k-step 4
// RUN: -m64 --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step unavailable: unsupported: k-induction needs one unnested loop, entered once
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The function holding the loop is called twice, and the assertion fails
// only after 150 iterations over both calls.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
static unsigned total;
static void count(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_uint() && i < 100) {
    ++i;
    ++total;
  }
}
int main(void) {
  count();
  count();
  __VERIFIER_assert(total != 150);
}
