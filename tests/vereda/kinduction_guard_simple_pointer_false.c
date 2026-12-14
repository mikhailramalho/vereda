// RUN: -m32 --k-induction --simple-path --explicit-state-search=false --max-k-step 5
// RUN: -m64 --k-induction --simple-path --explicit-state-search=false --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// A pointer load in the induction step cannot rely on the points-to set
// of the concrete prefix alone.
extern void __VERIFIER_error(void);
unsigned count, *slot = &count;
int main(void) {
  for (;;) {
    if (*slot == 3) __VERIFIER_error();
    ++*slot;
  }
}
