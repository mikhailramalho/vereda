// Two children write one local of their parent.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check|Protocol invariant excludes every conflicting access pair
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
void *child(void *arg) {
  *(int *)arg = 1;
  return 0;
}
void *w(void *arg) {
  pthread_t t[2];
  int x;
  for (int i = 0; i < 2; i++) pthread_create(&t[i], 0, child, &x);
  pthread_join(t[0], 0);
  pthread_join(t[1], 0);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, w, 0);
  pthread_join(t, 0);
  return 0;
}
