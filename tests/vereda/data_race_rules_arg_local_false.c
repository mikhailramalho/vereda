// The argument is the address of a local holding 1, not the integer 1.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check|Protocol invariant excludes every conflicting access pair
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
int x;
void *w(void *arg) {
  if ((long)arg != 1) x++;
  return 0;
}
int main(void) {
  pthread_t t, u;
  int one = 1;
  pthread_create(&t, 0, w, &one);
  pthread_create(&u, 0, w, &one);
  pthread_join(t, 0);
  pthread_join(u, 0);
  return 0;
}
