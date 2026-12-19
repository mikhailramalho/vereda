// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
// EXPECT-NOT: Static race check proved every shared access pair safe
#include <pthread.h>
union U { int *p; long l; };
int x;
union U u1, u2;
void *w(void *a) { *u2.p = 1; return 0; }
int main(void) {
  pthread_t t;
  u1.p = &x;
  u2.l = u1.l;
  pthread_create(&t, 0, w, 0);
  x = 2;
  pthread_join(t, 0);
  return 0;
}
