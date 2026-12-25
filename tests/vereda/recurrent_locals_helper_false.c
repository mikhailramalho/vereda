// RUN: --property termination --max-k-step 6
// EXPECT: ^FALSE_TERMINATION$
// The helpers get the address of a struct and of its field, one through the
// other, and never change the field the loop waits for.
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
struct state { unsigned left, seen; };
static void set(unsigned *place, unsigned value) { *place = value; }
static void step(struct state *s) { set(&s->seen, s->seen ^ 1u); }
int main(void) {
  struct state s;
  set(&s.left, __VERIFIER_nondet_uint());
  set(&s.seen, 0);
  while (s.left)
    step(&s);
  return 0;
}
