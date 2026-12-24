// Struct copies that are aligned: through a pointer at a multiple of the
// struct's alignment, of a packed struct, of a packed struct's member and of
// a union's member. A memcpy the user wrote needs no alignment, nor does
// __builtin_memcpy from a void or char pointer, as -fsanitize=alignment has it.
// RUN: --ub-alignment-check
// RUN: --ub-alignment-check -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <string.h>
struct S { int a; int b; };
struct __attribute__((packed)) K { int a; int b; };
struct __attribute__((packed)) Q { char c; struct S s; };
union U { struct S s; char c[8]; };
struct S g;
unsigned __VERIFIER_nondet_uint(void);
void __VERIFIER_assume(int);
static struct S member(struct Q *q) {
  g = q->s;
  q->s = g;
  return q->s;
}
int main(void) {
  _Alignas(8) char buf[32] = {0};
  unsigned i = __VERIFIER_nondet_uint();
  __VERIFIER_assume(i <= 16);
  void *p = buf + i;
  struct K k = *(struct K *)p;
  *(struct K *)p = k;
  g = member(p);
  memcpy(&g, (struct S *)p, sizeof g);
  memmove((struct S *)p, &g, sizeof g);
  __builtin_memcpy(&g, p, sizeof g);
  __builtin_memmove(p, &g, sizeof g);
  __builtin_memcpy(&g, (char *)p, sizeof g);
  __VERIFIER_assume(i % 4 == 0);
  struct S *s = p;
  g = *s;
  s[1] = g;
  union U *u = p;
  g = u->s;
  u->s = g;
  return g.a;
}
