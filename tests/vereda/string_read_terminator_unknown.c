// RUN: --unwind 3
// RUN: --unwind 3 -DTERMINATED --ub-uninit-check
// EXPECT: ^VERIFICATION UNKNOWN: incomplete: a string read through a pointer into one of many objects
// One of the objects the pointer may name has no zero byte, so the read
// runs past it: the walker cannot say which object, and must not call the
// read safe. With every object ending in a zero the read is safe, but
// under --ub-uninit-check the bytes before the zero need their own checks.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);
struct node {
  char *s;
  struct node *next;
};
struct node *h;

int main(void) {
  for (int k = 0; k < 2; k++) {
    struct node *n = malloc(sizeof *n);
    if (!n)
      return 0;
    n->s = malloc(3 * k + 2);
    if (!n->s) {
      free(n);
      return 0;
    }
    memset(n->s, 'a', 3 * k + 1);
#ifdef TERMINATED
    n->s[3 * k + 1] = 0;
#else
    n->s[3 * k + 1] = k == 1 ? 'a' : 0;
#endif
    n->next = h;
    h = n;
  }
  struct node *p = h;
  while (p->next && __VERIFIER_nondet_int())
    p = p->next;
  puts(p->s);
  return 0;
}
