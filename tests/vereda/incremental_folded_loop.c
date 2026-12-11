// Under incremental BMC, a loop whose exit test folds on every iteration
// runs to its end within the first bound instead of raising the bound once
// per iteration: strlen over a 200-character string and the error after it
// are both reached at bound 1 (#1325).
// RUN: --property-file %S/properties/unreach-call.prp -m32
// RUN: --property-file %S/properties/unreach-call.prp -m64
// EXPECT: Checking bound k = 1$
// EXPECT-NOT: Checking bound k = 2$
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>
extern void reach_error(void);
char s[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
int main(void) {
  if (strlen(s) == 200)
    reach_error();
  return 0;
}
