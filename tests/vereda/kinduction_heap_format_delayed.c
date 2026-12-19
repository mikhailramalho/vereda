// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 6
// Points-to hints change the induction schedule; require only the reachable error.
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <stdlib.h>
extern void reach_error(void);

int main(void) {
  char first[2] = "a", *p = first;
  for (int i = 0; i < 6; ++i) {
    char *q = malloc(2);
    if (!q) break;
    snprintf(q, 2, "%.1s", p);
    if (q[0] == 'e') reach_error();
    ++q[0];
    p = q;
  }
}
