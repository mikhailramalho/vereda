// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction

extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned g;

static void run(void) {
  unsigned start = g;
  unsigned i = 0;
  while (__VERIFIER_nondet_uint()) {
    ++g;
    ++i;
  }
  if (g != start + i)
    reach_error();
}

static void initialize(unsigned x) { g = x; }

int main(void) {
  if (__VERIFIER_nondet_uint()) {
    initialize(7);
    run();
  } else {
    initialize(13);
    run();
  }
  return 0;
}
