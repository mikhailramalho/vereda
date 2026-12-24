// The byte offset wraps, which is defined, and lands on another field.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check|Protocol invariant excludes every conflicting access pair
// EXPECT-NOT: ^TRUE$
#include <pthread.h>
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void abort(void);
struct s { int x, y, z; } s[4];
void *w(void *arg) {
  unsigned long i = __VERIFIER_nondet_ulong();
  if (i * 12 > 36) abort();
  *(int *)((char *)s + i * 12) = 1;
  return 0;
}
void *v(void *arg) { s[0].y = 1; return 0; }
int main(void) {
  pthread_t t, u;
  pthread_create(&t, 0, w, 0);
  pthread_create(&u, 0, v, 0);
  pthread_join(t, 0);
  pthread_join(u, 0);
  return 0;
}
