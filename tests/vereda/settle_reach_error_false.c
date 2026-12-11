// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// function-attrs can mark the empty error function memory(none)/willreturn.
// The property still observes its call; the native body makes it observable.
#ifdef NATIVE
int __VERIFIER_nondet_int(void) { return 5; }
#else
extern int __VERIFIER_nondet_int(void);
#endif
#ifdef NATIVE
#include <assert.h>
void reach_error(void) { assert(0); }
#else
void reach_error(void) {}
#endif
int main(void) {
  int x = __VERIFIER_nondet_int(), r;
  if (__builtin_add_overflow(x, 1, &r))
    return 0;
  if (r == 6)
    reach_error();
  return 0;
}
