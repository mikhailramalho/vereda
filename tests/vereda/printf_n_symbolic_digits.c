// MODE: FUTURE
// Vereda: verdict UNKNOWN
// RUN: -m32 --k-induction --max-k-step 5 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 5 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
extern void reach_error(void);
static int first, count;
int main(void) {
  for (unsigned i = 0; i < 200; ++i) {
    if (count >= 4)
      reach_error();
    printf("%*u%n", 1, i, &count);
  }
  return first;
}
