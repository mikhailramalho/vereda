// RUN: -m64 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
typedef void (*Callback)(unsigned *);
static __attribute__((noinline)) void forward(Callback call, unsigned *p) {
  call(p);
}
int main(void) {
  Callback call = (Callback)__VERIFIER_nondet_pointer();
  unsigned first = 0, second = 0;
  volatile unsigned untouched = 7;
  while (__VERIFIER_nondet_uint()) {
    forward(call, &first);
    forward(call, &second);
    if (untouched != 7) reach_error();
  }
}
