// RUN: -m32 --k-induction --property=valid-memcleanup
// RUN: -m64 --k-induction --property=valid-memcleanup
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Replaying cleanup input
// EXPECT: ^FALSE_MEMCLEANUP$
// Another allocation can fail after the list is built. Replay must keep that choice symbolic.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
struct node {
  struct node *next;
  unsigned key;
};
int main(void) {
  unsigned count = __VERIFIER_nondet_uint();
  if (count > 2)
    return 0;
  struct node *head = NULL;
  for (unsigned i = 0; i < count; ++i) {
    struct node *item = malloc(sizeof *item);
    if (!item)
      for (;;) {}
    item->next = head;
    item->key = i;
    head = item;
  }
  while (head) {
    struct node *item = head;
    head = item->next;
    if (item->key == 1) {
      void *p = malloc(1);
      if (!p)
        return 1;
      free(p);
    }
    free(item);
  }
  return 0;
}
