// RUN: -m32 --k-induction --property=valid-memcleanup
// RUN: -m64 --k-induction --property=valid-memcleanup
// EXPECT: Replaying cleanup input 2
// EXPECT: keep = 19;
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_MEMCLEANUP$
// Only the count is fixed at the first join. The later input must stay symbolic.
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);

struct link {
  struct link *next;
  unsigned index;
};

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 3)
    return 0;
  struct link *head = NULL;
  for (unsigned i = 0; i < n; ++i) {
    struct link *p = malloc(sizeof *p);
    if (!p)
      for (;;) {}
    p->next = head;
    p->index = i;
    head = p;
  }
  unsigned keep = __VERIFIER_nondet_uint();
  while (head) {
    struct link *p = head;
    head = p->next;
    if (p->index != 1 || keep != 19)
      free(p);
  }
  return 0;
}
