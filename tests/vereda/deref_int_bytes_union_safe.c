// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// A union's integer member written by a callee, then read as a pointer
// before any integer-to-pointer conversion (#1836).
#include <stdint.h>
union U {
  uintptr_t i;
  int *p;
};
int a[2];
static void set(union U *u, int i) {
  if (i == 2)
    u->i = (uintptr_t)&a[1];
  else
    u->p = &a[0];
}
int main(void) {
  union U u;
  int r = 0;
  for (int i = 0; i < 3; ++i) {
    set(&u, i);
    r += *u.p;
  }
  return r;
}
