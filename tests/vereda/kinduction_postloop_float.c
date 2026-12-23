// RUN: -m32 --incremental-bmc --k-induction --unlimited-k-steps --witness witness.yml --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: Inductive step k = 1 holds
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern float __VERIFIER_nondet_float(void);
extern void reach_error(void);
extern void abort(void);

void __VERIFIER_assert(int ok) {
  if (!ok)
    reach_error();
}

int main(void) {
  float x = 0;
  for (int i = 0; i < 3000000; ++i) {
    if (__VERIFIER_nondet_int()) {
      x = __VERIFIER_nondet_float();
      if (!(x >= -100.f && x <= 100.f))
        abort();
    }
    x = x / 3.1f * 3.1f;
  }
  __VERIFIER_assert(x >= -1000.f && x <= 1000.f);
}
