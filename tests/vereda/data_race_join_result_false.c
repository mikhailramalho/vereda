// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
// EXPECT-NOT: Static race check
// The address of cell leaves its thread only as the thread's result. Through
// it main points cell at y, which the last thread writes too.
#include <pthread.h>
static int x, y;
static int *cell = &x;
static void *giver(void *a) { return &cell; }
static void *writer(void *a) {
  y = 2;
  return 0;
}
int main(void) {
  pthread_t g, w;
  void *got = 0;
  pthread_create(&g, 0, giver, 0);
  pthread_join(g, &got);
  *(int **)got = &y;
  pthread_create(&w, 0, writer, 0);
  *cell = 1;
  pthread_join(w, 0);
  return x;
}
