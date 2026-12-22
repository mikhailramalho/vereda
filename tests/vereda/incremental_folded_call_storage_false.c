// RUN: -m32 --property-file %S/properties/unreach-call.prp --max-k-step 3 --folded-term-budget 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --max-k-step 3 --folded-term-budget 8
// EXPECT: ^FALSE_REACH$
// The call suspends the walker in every iteration. Returning from it
// must still count the completed iteration toward the storage estimate.
extern void reach_error(void);
__attribute__((noinline)) static unsigned step(unsigned x) { return x + 1; }
int main(void) {
  unsigned x = 0;
  for (int i = 0; i < 24; ++i)
    x = step(x);
  if (x == 24)
    reach_error();
}
