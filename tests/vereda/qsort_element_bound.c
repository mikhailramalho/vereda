// RUN: -m64 --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --max-k-step 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// qsort swaps whole elements, so the bound it needs is the number of
// elements, not the 40 bytes of one; each payload moves with its key.
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

struct e {
  int key;
  char pad[32];
  int tag;
};

static int cmp(const void *a, const void *b) {
  int x = ((const struct e *)a)->key, y = ((const struct e *)b)->key;
  return (x > y) - (x < y);
}

int main(void) {
  struct e a[3];
  for (int i = 0; i < 3; i++) {
    a[i].key = __VERIFIER_nondet_int();
    a[i].tag = ~a[i].key;
    a[i].pad[31] = (char)a[i].key;
  }
  qsort(a, 3, sizeof a[0], cmp);
  if (a[0].key > a[1].key || a[1].key > a[2].key)
    reach_error();
  for (int i = 0; i < 3; i++)
    if (a[i].tag != ~a[i].key || a[i].pad[31] != (char)a[i].key)
      reach_error();
  return 0;
}
