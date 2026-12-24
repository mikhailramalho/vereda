// RUN: -m32
// RUN: -m32 --property unreach-call
// EXPECT: ^VERIFICATION SUCCESSFUL$|^TRUE$
// An object whose life ended is not allocated: a returned frame, an earlier
// iteration's local, a closed block, freed and reallocated memory.
#include <stddef.h>
#include <stdlib.h>
extern void reach_error(void);
int __VERIFIER_is_allocated(const void *, size_t);
extern void use(char *);
__attribute__((noinline)) char *frame(void) {
  char x[4];
  use(x);
  char *volatile p = x;
  return p;
}
int main(void) {
  char *dead[4], *a = malloc(4);
  if (!a) return 0;
  dead[0] = frame();
  frame();
  for (int i = 0; i < 2; i++) { char y[4]; use(y); dead[1] = y; }
  { char z[4]; use(z); dead[2] = z; }
  dead[3] = a;
  char *b = realloc(a, 8);
  if (!b) return 0;
  for (int i = 0; i < 4; i++)
    if (__VERIFIER_is_allocated(dead[i], 1)) reach_error();
  if (!__VERIFIER_is_allocated(b, 8)) reach_error();
  free(b);
  if (__VERIFIER_is_allocated(b, 1)) reach_error();
}
