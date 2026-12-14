// RUN: -m32 --property-file %S/properties/unreach-call.prp --explicit-state-search=false --k-induction --simple-path --max-k-step 3
// RUN: -m64 --property-file %S/properties/unreach-call.prp --explicit-state-search=false --k-induction --simple-path --max-k-step 3
// EXPECT: Proved by k-induction at bound 2
// EXPECT: ^VERIFICATION SUCCESSFUL$

// Both cycles are closed. An arbitrary start in the unreachable 1,2
// cycle can delay the error indefinitely, but must repeat after two steps.
static unsigned state;
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

static void react(int input) {
  if (state == 2 && input == 1)
    reach_error();
  if (state == 0)
    state = 3;
  else if (state == 3)
    state = 0;
  else if (state == 1)
    state = 2;
  else
    state = 1;
}

int main(void) {
  for (;;)
    react(__VERIFIER_nondet_int());
}
