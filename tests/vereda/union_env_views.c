// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
// A union a call without a body fills: its integer and pointer views read
// the same bytes, so 8 is no null pointer (natively, fill writing 8 never
// reaches reach_error).
#include <stdint.h>
extern void reach_error(void);
union U { uintptr_t u; int *p; };
extern void fill(union U *);
int main(void) {
  union U x;
  fill(&x);
  if (x.u == 8 && x.p == 0)
    reach_error();
  return 0;
}
