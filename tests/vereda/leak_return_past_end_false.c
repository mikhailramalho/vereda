// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp --incremental-bmc --k-induction
// EXPECT: ^FALSE_MEMTRACK$
// The same stack, whose storage is never freed.
#include <stdlib.h>
struct stack {
  int *top;
  int n;
} *s;
void init(void) {
  s = malloc(sizeof *s);
  if (!s)
    exit(0);
  int *b = malloc(4 * sizeof *b);
  if (!b) {
    free(s);
    exit(0);
  }
  s->top = b + 4;
  s->n = 0;
}
void push(int x) {
  *--s->top = x;
  s->n++;
}
int main(void) {
  init();
  push(1);
  free(s);
  return 0;
}
