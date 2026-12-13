// RUN: -m32 --property-file %S/properties/unreach-call.prp --explicit-state-search=false --k-induction --max-k-step 2
// RUN: -m64 --property-file %S/properties/unreach-call.prp --explicit-state-search=false --k-induction --max-k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction

extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

static int state = 1;

static void react(int input) {
  if (state == 5)
    reach_error();
  if (input == 3 && state == 6)
    state = 5;
  if (input == 1)
    state = 4;
  else if (input == 2)
    state = 7;
}

int main(void) {
  for (;;)
    react(__VERIFIER_nondet_int());
}
