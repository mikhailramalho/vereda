// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
#include <string.h>
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  char *previous = 0;
  unsigned step = 0;
  while (__VERIFIER_nondet_uint() && step < 4) {
    char *p = aligned_alloc(16, 16);
    if (!p) break;
    p[0] = 1;
    if (previous) {
      previous[0] = 1;
      if (step == 3 && previous[0] == 2) reach_error();
      free(previous);
    }
    previous = p;
    ++step;
  }
  free(previous);
}
