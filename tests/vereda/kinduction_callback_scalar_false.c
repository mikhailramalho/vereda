// RUN: -m64 --k-induction --max-k-step 6 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 6 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The callback can overwrite a scalar even after a constant store.
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
extern float __VERIFIER_nondet_float(void);
typedef void (*Callback)(float *);
static __attribute__((noinline)) void forward(Callback call, float *p) {
  call(p);
}
int main(void) {
  Callback call = (Callback)__VERIFIER_nondet_pointer();
  float sample = 0;
  unsigned i = 0;
  while (__VERIFIER_nondet_uint()) {
    if (i == 0) {
      sample = 0;
      forward(call, &sample);
    }
    if (i == 3 && sample != 0) reach_error();
    ++i;
  }
}
