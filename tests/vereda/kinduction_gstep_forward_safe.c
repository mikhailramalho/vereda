// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction

extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned g;

static void advance(unsigned *p) { *p += 3; }

static void twice(unsigned *p) {
  advance(p);
  advance(p);
}

static void run(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_uint()) {
    twice(&g);
    ++i;
  }
  if (g != 6 * i)
    reach_error();
}

int main(void) {
  run();
  return 0;
}
