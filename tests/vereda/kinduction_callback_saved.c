// RUN: -m64 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
typedef void (*Callback)(unsigned *);
static unsigned first, second;
static unsigned *volatile slot = &first;

int main(void) {
  Callback call = (Callback)__VERIFIER_nondet_pointer();
  unsigned *saved = slot;
  slot = &second;
  while (__VERIFIER_nondet_uint()) {
    call(saved);
    if (second) reach_error();
  }
}
