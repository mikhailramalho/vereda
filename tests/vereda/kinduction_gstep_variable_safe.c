// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction

extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned g;

static void advance(unsigned n) {
  for (unsigned j = 0; j < n; ++j)
    g += 4;
}

static void run(void) {
  while (__VERIFIER_nondet_uint()) {
    advance(__VERIFIER_nondet_uint() & 3);
  }
  if ((g & 3) != 0)
    reach_error();
}

int main(void) {
  run();
  return 0;
}
