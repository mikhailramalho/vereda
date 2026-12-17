// RUN: -m64 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The maximum can forward an address. Keep the wide header when the
// source reaches the callback through a numeric intrinsic.
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
typedef __UINTPTR_TYPE__ Word;
typedef void (*Callback)(Word *);
static __attribute__((noinline)) Word larger(Word x, Word y) {
  return __builtin_elementwise_max(x, y);
}
int main(void) {
  Callback call = (Callback)__VERIFIER_nondet_pointer();
  volatile unsigned observed = 7;
  Word link = 0;
  unsigned i = 0;
  while (__VERIFIER_nondet_uint()) {
    if (i == 0) {
      link = larger((Word)&observed, __VERIFIER_nondet_uint());
      call(&link);
    }
    if (observed != 7) reach_error();
    ++i;
  }
}
