// C23's %i, which glibc gives a name of its own, reads a 0b prefix, and the
// earlier %i stops after its zero.
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
extern int __isoc23_sscanf(const char *, const char *, ...);
extern int __isoc99_sscanf(const char *, const char *, ...);
extern _Bool __VERIFIER_nondet_bool(void);
int main(void) {
  char b[] = "-0b101";
  if (__VERIFIER_nondet_bool())
    b[2] = 'B';
  int u = 5, v = 5;
  assert(__isoc23_sscanf(b, "%i", &u) == 1);
  assert(__isoc99_sscanf(b, "%i", &v) == 1);
  assert(u == -5);
  assert(v == 0);
  return 0;
}
