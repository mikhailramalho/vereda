// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction
// EXPECT: ^FALSE_REACH$
// Testing another field must leave the saved allocation fallible.

#include <stdlib.h>
extern void reach_error(void);

struct record {
  int *data;
  int *other;
  unsigned tag;
};
struct holder {
  unsigned id;
  struct record *item;
};

int main(void) {
  struct holder *h = malloc(sizeof *h);
  if (!h)
    exit(1);
  h->item = malloc(sizeof *h->item);
  if (!h->item)
    exit(1);
  h->item->other = (int *)&h->id;
  h->item->data = malloc(16);
  h->item->tag = 42;
  if (!h->item->other)
    exit(1);
  if (!h->item->data || h->item->tag != 42)
    reach_error();
  return 0;
}
