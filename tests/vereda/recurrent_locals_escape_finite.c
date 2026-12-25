// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// The field's address is in a global, through which a helper ends the loop.
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct state { unsigned n, other; };
static unsigned *place;
static void step(void) { *place -= 1u; }
int main(void) {
  struct state s;
  s.n = __VERIFIER_nondet_uint();
  place = &s.n;
  while (s.n)
    step();
  return 0;
}
