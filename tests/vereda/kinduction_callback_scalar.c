// RUN: -m64 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
  volatile unsigned untouched = 7;
  while (__VERIFIER_nondet_uint()) {
    sample = __VERIFIER_nondet_float();
    forward(call, &sample);
    if (untouched != 7) reach_error();
  }
}
