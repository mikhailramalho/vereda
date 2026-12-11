// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// An inline asm with a "memory" clobber may write the globals its text
// names and what its pointer operands reach, but not a global it has no way
// to, a local whose address nothing holds, or a constant (#1370).
#include <stdlib.h>
void reach_error(void) { abort(); }

int g;
int other = 5;
static const int limit = 3;

int main(void) {
  int kept = 7;
  __asm__ __volatile__("movl $1, g(%%rip)" : : : "memory");
  if (kept != 7 || limit != 3 || other != 5)
    reach_error();
  return 0;
}
