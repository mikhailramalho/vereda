// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --simple-path --max-k-step 2
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --simple-path --max-k-step 2
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$

// The saturating counter distinguishes repeated states until it reaches 10.
// Excluding 1 and 2 together suffices to prove the closed cycle.
static unsigned state;
static unsigned count;
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

static void react(int input) {
  if (count < 10)
    ++count;
  if (state == 2 && input == 1 && count == 10)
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
