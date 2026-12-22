// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/valid-memsafety.prp
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^TRUE$
// The replacement is already live when the old pointer is released.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  unsigned char *last = NULL;
  while (__VERIFIER_nondet_int()) {
    unsigned char *next = malloc(4);
    if (!next)
      abort();
    unsigned char *alias = last;
    if (last) {
#ifdef STALE
      if (__VERIFIER_nondet_int())
        free(alias);
#endif
      last[3] = 1;
      free(last);
#ifdef TWICE
      free(alias);
#endif
    }
#ifdef RETAIN
    if (last && __VERIFIER_nondet_int())
      continue;
#endif
    last = next;
  }
  abort();
}
