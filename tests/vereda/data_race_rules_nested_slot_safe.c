// A worker passes another slot than the one it joins.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
#include <pthread.h>
int x;
void *w1(void *a) { return 0; }
void *w2(void *a) { x = 1; return 0; }
void *w(void *q) {
  pthread_t a, t;
  pthread_create(&a, 0, w1, 0);
  pthread_create(&t, 0, w2, &a);
  pthread_join(t, 0); 
  return 0;
}
int main() {
  pthread_t c;
  pthread_create(&c, 0, w, 0);
  pthread_join(c, 0);
  x = 2;
  return 0;
}
