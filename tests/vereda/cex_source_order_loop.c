// Promoted stores precede local debug records on every loop iteration.
// RUN: --unwind 4 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --unwind 4 --property-file %S/properties/unreach-call.prp
// EXPECT: (?s)  hits = 1;.*  copy = 1;.*  hits = 2;.*  copy = 2;.*  hits = 3;.*  copy = 3;
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern void __VERIFIER_assume(int);
int hits;
void reach_error(void) { exit(1); }
int main(void) {
  for (int i = 0; i < 3; ++i) {
    hits = i + 1;
    int copy = hits;
    __VERIFIER_assume(copy > 0);
  }
  reach_error();
}
