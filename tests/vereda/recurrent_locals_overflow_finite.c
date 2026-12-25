// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// The helper's sum overflows, which ends every run: no state repeats.
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct state { int n; };
static void step(struct state *s) { s->n = s->n + 1; }
int main(void) {
  struct state s;
  s.n = __VERIFIER_nondet_int();
  while (s.n > 0)
    step(&s);
  return 0;
}
