// RUN: -m32 --property-file %S/properties/unreach-call.prp --explicit-state-search=false --k-induction --simple-path --max-k-step 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --explicit-state-search=false --k-induction --simple-path --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// Each masked access fits the snapshot budget, but the union exceeds it.
// The counter can advance while both arrays remain unchanged.
unsigned char a[4096], b[4096];
unsigned count[2];
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  for (;;) {
    unsigned i = __VERIFIER_nondet_uint() & 4095;
    unsigned step = a[i] + b[i] + 1;
    if ((count[i & 1] += step) == 4) reach_error();
  }
}
