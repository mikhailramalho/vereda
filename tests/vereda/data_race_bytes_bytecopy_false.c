// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
// EXPECT-NOT: Static race check proved every shared access pair safe
#include <pthread.h>
int x;
int *src = &x;
int *dst;
void *w(void *a) { *dst = 1; return 0; }
int main(void) {
  pthread_t t;
  for (int i = 0; i < (int)sizeof(int *); i++)
    ((char *)&dst)[i] = ((char *)&src)[i];
  pthread_create(&t, 0, w, 0);
  x = 2;
  pthread_join(t, 0);
  return 0;
}
