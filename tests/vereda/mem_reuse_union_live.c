// RUN: -m32 --unwind 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Reading pointer representations observes an address, without ptrtoint (#1677).
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
void reach_error(void) { exit(42); }
union bits { int *p; uintptr_t u; };
union bits saved, current;
int main(void) {
  int *p = malloc(4);
  if (!p) return 0;
  saved.p = p;
  
  int *q = malloc(4);
  if (!q) { free(p); return 0; }
  current.p = q;
  if (saved.u == current.u) reach_error();
  free(q);
  free(p);
  return 0;
}
