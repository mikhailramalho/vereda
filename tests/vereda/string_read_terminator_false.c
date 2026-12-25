// RUN: --unwind 3 -DCASE=1
// RUN: --unwind 3 -DCASE=1 -DPRINTF
// RUN: --unwind 101 -DCASE=2
// RUN: --unwind 101 -DCASE=3
// RUN: --unwind 2 -DCASE=4
// EXPECT: ^VERIFICATION FAILED$
// A zero in an object's last byte says nothing for an object already freed
// (1), for the paths that overwrite it (2), for a read starting one past
// the end (3), or for an object freed before the read (4).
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
  free(h->next->s);
  struct node *p = h;
  while (p->next && __VERIFIER_nondet_int())
    p = p->next;
#ifdef PRINTF
  printf("%s\n", p->s);
#else
  puts(p->s);
#endif
#elif CASE == 2 || CASE == 3
  char buf[100];
  for (int k = 0; k < 100; k++)
    buf[k] = __VERIFIER_nondet_char();
  buf[99] = 0;
  unsigned i = __VERIFIER_nondet_uint();
#if CASE == 2
  if (__VERIFIER_nondet_int())
    buf[99] = 'x';
  if (i >= 100)
    return 0;
#else
  if (i > 100)
    return 0;
#endif
  puts(buf + i);
#else
  unsigned long n = __VERIFIER_nondet_ulong();
  if (!n)
    return 0;
  char *s = malloc(n);
  if (!s)
    return 0;
  s[n - 1] = 0;
  free(s);
  puts(s);
#endif
  return 0;
}
