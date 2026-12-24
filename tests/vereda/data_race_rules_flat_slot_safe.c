// The argument of the joined thread is another slot.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
#include <pthread.h>
int x;
void *w1(void *a) { return 0; }
void *w2(void *a) { x = 1; return 0; }
int main() {
  pthread_t a, t;
  pthread_create(&a, 0, w1, 0);
  pthread_create(&t, 0, w2, &a);
  pthread_join(t, 0);
  x = 2;
  return 0;
}
