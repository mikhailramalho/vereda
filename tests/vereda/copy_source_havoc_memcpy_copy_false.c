// RUN: -m64 -DCOPY_SIZE=1023 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCOPY_SIZE=1024 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCOPY_SIZE=1025 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCOPY_SIZE=1500 --property-file %S/properties/unreach-call.prp
// RUN: -m64 -DCOPY_SIZE=4096 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCOPY_SIZE=1023 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCOPY_SIZE=1024 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCOPY_SIZE=1025 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCOPY_SIZE=1500 --property-file %S/properties/unreach-call.prp
// RUN: -m32 -DCOPY_SIZE=4096 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// expect FAILED: ext may write through the pointer copied into b
#include <stdlib.h>
#include <string.h>
void reach_error(void) { abort(); }
struct big { int *p; char pad[4096]; };
extern unsigned long __VERIFIER_nondet_ulong(void);
#define ext(p) ((void (*)(struct big *))__VERIFIER_nondet_ulong())(p)
int main(void) {
  struct big *a = malloc(sizeof *a), *b = malloc(sizeof *b);
  int *y = malloc(sizeof *y);
  if (!a || !b || !y) return 0;
  *y = 0;
  a->p = y;
  memcpy(b, a, COPY_SIZE);
  a->p = 0;
  ext(b);
  if (*y != 0) reach_error();
  return 0;
}
