// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: forgotten memory
// As leak_tail_call_result_safe.c, but the returned block is not freed.
#include <stdlib.h>
struct node {
  struct node *next;
};
static struct node *last(struct node *l) {
  return l->next ? last(l->next) : l;
}
int main(void) {
  struct node *a = calloc(1, sizeof *a), *b = calloc(1, sizeof *b);
  if (!a || !b)
    exit(0);
  a->next = b;
  struct node *l = last(a);
  free(a);
  a = NULL;
  b = NULL;
  l = NULL;
  return 0;
}
