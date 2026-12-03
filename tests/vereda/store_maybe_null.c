// RUN: --property-file %S/properties/unreach-call.prp --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$

// A store through a pointer that may be null writes nothing on its null
// side (undefined, and a property of its own): the memory outside the
// program does not take the pointer stored, so the unknown call, which may
// write that memory and what it points to, leaves x alone (#774).
#include <stdlib.h>

extern void reach_error(void);
extern void opaque(void);

int main(void) {
  int *x = malloc(sizeof *x);
  if (!x)
    return 0;
  *x = 1;
  int **h = malloc(sizeof *h);
  if (!h)
    return 0;
  *h = x;
  int **a = malloc(sizeof *a);
  *a = *h;
  opaque();
  if (*x != 1)
    reach_error();
  return 0;
}
