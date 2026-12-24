// Twelve-byte elements with a checked index: the fields never meet.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
#include <pthread.h>
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
struct s { int x, y, z; } s[4];
void *w(void *arg) {
  int i = __VERIFIER_nondet_int();
  if (i < 0 || i > 3) abort();
  s[i].x = 1;
  return 0;
}
void *v(void *arg) {
  int i = __VERIFIER_nondet_int();
  if (i < 0 || i > 3) abort();
  s[i].y = 1;
  return 0;
}
int main(void) {
  pthread_t t, u;
  pthread_create(&t, 0, w, 0);
  pthread_create(&u, 0, v, 0);
  pthread_join(t, 0);
  pthread_join(u, 0);
  return 0;
}
