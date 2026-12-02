// A read of a struct field after the struct is freed fails: the access is
// at n + 8 (n + 4 on 32 bits), but n's object is the one freed.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.invalidated-dynamic-object\.1\]  line 20  dereference failure: invalidated dynamic object$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>

struct node {
  long key;
  struct node *next;
};

int main(void) {
  struct node *n = malloc(sizeof *n);
  if (!n)
    return 0;
  n->next = 0;
  free(n);
  return n->next != 0;
}
