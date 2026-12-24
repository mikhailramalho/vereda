// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --simple-path --max-k-step 3
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --simple-path --max-k-step 3
// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --lazy-simple-path --max-k-step 3
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --lazy-simple-path --max-k-step 3
// EXPECT: ^VERIFICATION FAILED$

// The third visit can fail. Distinguish the global writes in the callee.
static unsigned state;
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

static void react(int input) {
  if (state == 2 && input == 1)
    reach_error();
  if (state == 0)
    state = 3;
  else if (state == 3)
    state = 2;
  else if (state == 1)
    state = 2;
  else
    state = 1;
}

int main(void) {
  for (;;)
    react(__VERIFIER_nondet_int());
}
