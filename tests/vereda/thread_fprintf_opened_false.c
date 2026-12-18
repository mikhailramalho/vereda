// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
#include <stdio.h>
static FILE *output;
static char text[] = "hello";
static void *worker(void *unused) {
  fprintf(output, "message: %s (%d)\n", text, 7);
  return 0;
}
int main(void) {
  output = tmpfile();
  if (!output) return 0;
  pthread_t t;
  if (pthread_create(&t, 0, worker, 0)) return 0;
  fprintf(output, "message: %s (%d)\n", "world", 8);
  text[0] = 'H';
  pthread_join(t, 0);
  return 0;
}
