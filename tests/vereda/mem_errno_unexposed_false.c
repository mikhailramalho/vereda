// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// The library can provide a pointer to errno without a program-side address escape.
#include <assert.h>
#include <errno.h>
extern int *__VERIFIER_nondet_pointer(void);
#ifdef NATIVE_TEST
int *__VERIFIER_nondet_pointer(void) { return &errno; }
#endif
void reach_error(void) { assert(0); }
int main(void) {
  errno = 0;
  int *p = __VERIFIER_nondet_pointer();
  *p = 1;
  if (errno == 1)
    reach_error();
  return 0;
}
