// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction
// EXPECT: ^FALSE_REACH$
// A partially overlapping write can change the result of the null test.

#include <stdlib.h>
extern void reach_error(void);

union record {
  int *data;
  unsigned tag;
};
struct holder {
  unsigned id;
  union record *item;
};

int main(void) {
  struct holder *h = malloc(sizeof *h);
  if (!h)
    exit(1);
  h->item = malloc(sizeof *h->item);
  if (!h->item)
    exit(1);
  int *p = malloc(16);
  h->item->data = p;
  h->item->tag = 42;
  if (!h->item->data)
    exit(1);
  if (!p)
    reach_error();
  return 0;
}
