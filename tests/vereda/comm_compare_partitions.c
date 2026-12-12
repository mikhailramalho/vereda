// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A getopt exchange gives each argument its own arbitrary byte array.
// memcmp must share the object dispatch across successive byte reads,
// while retaining independent contents for different objects.
#include <getopt.h>
#include <string.h>

char a[1024] = "a", b[1024] = "b", c[1024] = "c", d[1024] = "d";
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

int main(void) {
  char *argv[] = {a, b, c, d, 0};
  getopt(4, argv, "123z");
  char *p = __VERIFIER_nondet_pointer();
  __VERIFIER_assume(p == a || p == b || p == c || p == d);
  unsigned offset = __VERIFIER_nondet_uchar();
  __VERIFIER_assume(offset == 0);
  char *q = p + offset;
  if (memcmp(p, q, 64) != 0)
    reach_error();
#ifdef DIFFERENT
  if (memcmp(p, a, 64) != 0)
    reach_error();
#endif
  return 0;
}
