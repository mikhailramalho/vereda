// RUN: -m64 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
typedef void (*Callback)(unsigned *);
static __attribute__((noinline)) unsigned count(unsigned x) {
  return __builtin_popcount(x);
}
int main(void) {
  Callback call = (Callback)__VERIFIER_nondet_pointer();
  volatile unsigned untouched = 7;
  unsigned sample = 0;
  while (__VERIFIER_nondet_uint()) {
    sample = count(__VERIFIER_nondet_uint());
    call(&sample);
    if (untouched != 7) reach_error();
  }
}
