// RUN: --unwind 3 -DCASE=1
// RUN: --unwind 3 -DCASE=1 -DPRINTF
// RUN: --unwind 101 -DCASE=2
// RUN: --unwind 2 -DCASE=3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A string whose object ends in a zero byte ends inside it from any offset
// in bounds, whichever of several objects the pointer names (1), wherever
// in a large object it starts (2) and whatever the object's size is (3).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
extern char __VERIFIER_nondet_char(void);
struct node {
  char *s;
  struct node *next;
};
struct node *h;

int main(void) {
#if CASE == 1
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
    n->s[3 * k + 1] = 0;
    n->next = h;
    h = n;
  }
  struct node *p = h;
  while (p->next && __VERIFIER_nondet_int())
    p = p->next;
#ifdef PRINTF
  printf("%s\n", p->s);
#else
  puts(p->s);
#endif
#elif CASE == 2
  char buf[100];
  for (int k = 0; k < 100; k++)
    buf[k] = __VERIFIER_nondet_char();
  buf[99] = 0;
  unsigned i = __VERIFIER_nondet_uint();
  if (i >= 100)
    return 0;
  puts(buf + i);
#else
  unsigned long n = __VERIFIER_nondet_ulong();
  if (!n)
    return 0;
  char *s = malloc(n);
  if (!s)
    return 0;
  s[n - 1] = 0;
  puts(s);
  free(s);
#endif
  return 0;
}
