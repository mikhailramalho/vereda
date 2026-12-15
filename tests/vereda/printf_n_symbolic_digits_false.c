// RUN: -m32 --k-induction --max-k-step 5 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 5 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
extern void reach_error(void);
static int first, count;
int main(void) {
  for (unsigned i = 0; i < 200; ++i) {
    if (count >= 3)
      reach_error();
    printf("%*u%n", 3, i, &count);
  }
  return first;
}
