// RUN: -m64 --k-induction --max-k-step 6 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 6 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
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
  unsigned i = 0;
  while (__VERIFIER_nondet_uint()) {
    if (i == 0) call(saved);
    if (i++ == 3 && first) reach_error();
  }
}
