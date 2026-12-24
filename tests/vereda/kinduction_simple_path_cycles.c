// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --lazy-simple-path --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --lazy-simple-path --max-k-step 4
// EXPECT: Proved by k-induction at bound 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The arbitrary prefix can stay in either unreachable cycle.
// Excluding only the repeat seen in its first model is insufficient.
static unsigned state;
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static void react(int input) {
  if ((state == 2 || state == 6) && input == 1)
    reach_error();
  switch (state) {
  case 0: state = 3; break;
  case 3: state = 0; break;
  case 1: state = 2; break;
  case 2: state = 1; break;
  case 4: state = 5; break;
  case 5: state = 6; break;
  default: state = 4; break;
  }
}
int main(void) {
  for (;;)
    react(__VERIFIER_nondet_int());
}
