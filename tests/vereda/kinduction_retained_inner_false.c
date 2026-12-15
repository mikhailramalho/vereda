// RUN: -m32 --k-induction --max-k-step 6 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 6 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The inner machine needs three safe predecessors. A changing outer
// counter prevents the stateless reduction, so its checked prefix is retained.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void);
int main(void) {
  unsigned visits = 0;
  while (__VERIFIER_nondet_uint() && visits < 100) {
    unsigned x = 0;
    while (__VERIFIER_nondet_uint()) {
      if (x == 4) __VERIFIER_error();
      x = x == 0 ? 5 : x == 5 ? 2 : x == 1 ? 0 : x == 2 ? 3 : x == 3 ? 4 : x == 4 ? 2 : 6;
    }
    ++visits;
  }
  if (visits > 100) __VERIFIER_error();
  return 0;
}
