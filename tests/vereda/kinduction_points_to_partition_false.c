// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

static int a = 0, target = 7;
static int *table[2] = { &a, &target };

int main(void) {
  while (__VERIFIER_nondet_uint()) {
    unsigned i = __VERIFIER_nondet_uint() & 1u;
    int *p = table[i];
    *p = (int)__VERIFIER_nondet_uint();
    if (target != 7)
      reach_error();
  }
}
