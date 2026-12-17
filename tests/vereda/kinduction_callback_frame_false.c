// RUN: -m64 --k-induction --max-k-step 6 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 6 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Both actuals matter even when the call is skipped in the failing iteration.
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
  unsigned i = 0;
  while (__VERIFIER_nondet_uint()) {
    if (i == 0) {
      forward(call, &first);
      forward(call, &second);
    }
    if (i == 3 && second) reach_error();
    ++i;
  }
}
