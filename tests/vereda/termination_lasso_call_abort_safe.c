// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// The loop has no exit and may look endless, but every run ends at its
// fourth tick: abort, two calls down, ends the run, and a path that ends
// there never comes back to the loop header (#1372).
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
unsigned phase, noise;
static void fail(void) { abort(); }
static void tick(int input) {
  noise = input == 1;
  phase = (phase + 1) & 3;
  if (phase == 0)
    fail();
}
int main(void) {
  while (1)
    tick(__VERIFIER_nondet_int());
}
