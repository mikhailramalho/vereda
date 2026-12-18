// FILES: helper.c
// RUN: -m32 --incremental-bmc --k-induction --property-file %S/../properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/../properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// A typedef'd anonymous struct names one type in both files (C17 6.2.7p1).
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);
#include "t.h"

int main(void) {
  T t = {1}, zero = {0};
  hook(&zero); // keeps f address-taken
  void (*p)(T *) = (void (*)(T *))__VERIFIER_nondet_pointer();
  p(&t);
}

#ifdef VEREDA_NATIVE
void *__VERIFIER_nondet_pointer(void) { return (void *)hook; }
void reach_error(void) { __builtin_trap(); }
#endif
