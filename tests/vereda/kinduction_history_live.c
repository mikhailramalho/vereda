// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/valid-memsafety.prp
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^TRUE$
// A successful allocation stays live until the next iteration when the
// loop and its callees cannot release any generation.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
#ifdef BAD
__attribute__((noinline)) void discard(unsigned char *p) { free(p); }
#endif
int main(void) {
  unsigned char *last = NULL;
  while (__VERIFIER_nondet_int()) {
    if (last)
      last[3] = 1;
    last = malloc(4);
    if (!last)
      abort();
#ifdef BAD
    discard(last);
#endif
  }
  abort();
}
