// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/valid-memsafety.prp
// EXPECT: Historical observation is not modeled
// EXPECT: ^FALSE_DEREF$
// Two generations at one site have different sizes. Reusing the first
// generation's extent would hide the third iteration's invalid write.
#include <stdlib.h>
extern size_t __vereda_object_size(const void *);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned char *p = NULL;
  unsigned n = 8;
  while (__VERIFIER_nondet_int()) {
    if (p && __vereda_object_size(p) < 8)
      ((volatile unsigned char *)p)[7] = 1;
    p = malloc(n);
    if (!p)
      abort();
    n = 7;
  }
  abort();
}
