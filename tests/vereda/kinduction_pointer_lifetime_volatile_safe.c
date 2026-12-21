// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
static unsigned data[100];
static unsigned *volatile seed = data;
int main(void) {
  unsigned *p = seed;
  for (unsigned i = 0; i < 100 && __VERIFIER_nondet_uint(); ++i) {
    volatile unsigned tmp[1];
    tmp[0] = *p;
    if (tmp[0] != *p) reach_error();
    ++p;
  }
  return 0;
}
