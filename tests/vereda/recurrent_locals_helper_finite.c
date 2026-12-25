// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// The twin of recurrent_locals_helper_false.c whose helper changes the field
// the loop waits for on every second turn only: one turn repeats its value.
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct state { unsigned left, seen; };
static void set(unsigned *place, unsigned value) { *place = value; }
static void step(struct state *s) {
  set(&s->seen, s->seen ^ 1u);
  if (!s->seen)
    set(&s->left, s->left - 1u);
}
int main(void) {
  struct state s;
  set(&s.left, __VERIFIER_nondet_uint());
  set(&s.seen, 0);
  while (s.left)
    step(&s);
  return 0;
}
