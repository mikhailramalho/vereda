// A global pointer holds another handle than the joined one.
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
#include <pthread.h>
int x;
pthread_t *gp;
void *w1(void *a) { return 0; }
void *w2(void *a) { x = 1; return 0; }
int main() {
  pthread_t a, b;
  gp = &a;
  pthread_create(&a, 0, w1, 0);
  pthread_create(&b, 0, w2, 0);
  pthread_join(*gp, 0);
  pthread_join(b, 0);
  x = 2;
  return 0;
}
