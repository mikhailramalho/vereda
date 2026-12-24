// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --no-scalar-reachability
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4 --no-scalar-reachability
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
extern void (*ext_cb)(void *);

int main(void) {
  void *prev = 0;
  while (__VERIFIER_nondet_uint()) {
    int local = 0;
    void *cur = malloc(sizeof(int));
    if (!cur)
      break;
    if (ext_cb && prev)
      ext_cb(prev);
    if (local != 0)
      reach_error();
    prev = cur;
  }
  return 0;
}
