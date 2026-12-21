// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  char *prev = 0;
  int dummy = 0;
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
      if (dot) {
        if (dot < prev)
          reach_error();
        dummy += strcmp(dot, ".b");
      }
      char *hit = memchr(prev, 'a', 8);
      if (hit && (size_t)(hit - prev) >= 8)
        reach_error();
      size_t len = strnlen(prev, 15);
      if (len > 15)
        reach_error();
    }
    prev = cur;
  }
  return dummy & 0;
}
