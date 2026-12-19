// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
// EXPECT-NOT: Static race check proved every shared access pair safe
#include <pthread.h>
struct S { int *p; };
int x;
struct S s1, s2;
void *w(void *a) { *s2.p = 1; return 0; }
int main(void) {
  pthread_t t;
  s1.p = &x;
  s2 = s1;
  pthread_create(&t, 0, w, 0);
  x = 2;
  pthread_join(t, 0);
  return 0;
}
