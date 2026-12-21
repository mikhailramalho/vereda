// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

static int a = 0, b = 0, untouched = 0;
static int *table[2] = { &a, &b };

int main(void) {
  int init = (int)(__VERIFIER_nondet_uint() & 1u) + 7;
  untouched = init;
  while (__VERIFIER_nondet_uint()) {
    unsigned i = __VERIFIER_nondet_uint() & 1u;
    int *p = table[i];
    *p = (int)__VERIFIER_nondet_uint();
    if (untouched != init)
      reach_error();
  }
}
