// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --simple-path --max-k-step 2
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --simple-path --max-k-step 2
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$

// The two counters rotate together. Reset can change their distance,
// but preserves disequality.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static unsigned x, y = 1;
static void step(unsigned n) {
  if (x == y && n == 1)
    reach_error();
  if (n == 2) {
    x = x >= 7 ? 0 : x + 1;
    y = y >= 7 ? 0 : y + 1;
  } else if (n == 3) {
    x = 3;
    y = 5;
  }
}
int main(void) {
  for (;;)
    step(__VERIFIER_nondet_int());
}
