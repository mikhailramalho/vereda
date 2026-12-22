// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/valid-memsafety.prp
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^TRUE$
// At the loop header any non-null p points to the previous allocation.
// Abort keeps the example focused on bounds rather than exit leaks.
#include <stdlib.h>
extern size_t __vereda_object_size(const void *);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned char *p = NULL;
  while (__VERIFIER_nondet_int()) {
    if (p) {
      size_t n = __vereda_object_size(p);
#ifdef BAD
      if (n == 7)
#else
      if (n != 7)
#endif
        ((volatile unsigned char *)p)[7] = 1;
    }
    p = malloc(7);
    if (!p)
      abort();
  }
  abort();
}
