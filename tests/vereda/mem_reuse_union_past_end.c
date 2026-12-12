// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// SROA reads the union's pointer back through ptrtoint and inttoptr. With no
// call between that may free, the rebuilt pointer keeps arr's provenance,
// past its end too (github_9937_nested.c, #1667). base + 100 goes past arr
// as ESBMC's test does, through a plain pointer, so no sanitizer flags it.
#include <stdlib.h>

void reach_error(void) { abort(); }

int main(void) {
  union {
    int *p;
    struct {
      long x;
      int *b;
    } s;
  } u;
  int arr[2];
  int *base = arr;
  u.p = base + 100;
  u.s.b = 0;
  if (u.p != base + 100) reach_error();
  if (u.s.b != 0) reach_error();
  return 0;
}
