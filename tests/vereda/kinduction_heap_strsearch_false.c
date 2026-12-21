// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  char *prev = 0;
  while (__VERIFIER_nondet_uint()) {
    char *cur = calloc(1, 16);
    if (!cur)
      break;
    cur[0] = 'a';
    cur[1] = '.';
    cur[2] = 'b';
    cur[3] = '\0';
    if (prev) {
      char *dot = strrchr(prev, '.');
      if (dot && dot[0] == '.')
        reach_error();
    }
    prev = cur;
  }
  return 0;
}
