// RUN: -m64 --k-induction --max-k-step 6 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 6 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A pure transformation of fresh bits cannot protect its destination
// from a later callback write.
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
typedef void (*Callback)(unsigned *);
static __attribute__((noinline)) unsigned count(unsigned x) {
  return __builtin_popcount(x);
}
int main(void) {
  Callback call = (Callback)__VERIFIER_nondet_pointer();
  unsigned i = 0;
  unsigned sample = 0;
  while (__VERIFIER_nondet_uint()) {
    if (i == 0) {
      sample = count(__VERIFIER_nondet_uint());
      call(&sample);
    }
    if (i == 3 && sample > 32) reach_error();
    ++i;
  }
}
