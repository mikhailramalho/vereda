// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
#include <stdio.h>
static char text[] = "hello";
static void *writer(void *unused) {
  text[0] = 'H';
  return 0;
}
int main(void) {
  pthread_t t;
  if (pthread_create(&t, 0, writer, 0)) return 0;

  fprintf(stderr, "message: %s (%d)\n", text, 7);
  fflush(stderr);
  pthread_join(t, 0);
  return 0;
}
