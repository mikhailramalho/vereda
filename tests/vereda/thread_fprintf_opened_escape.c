// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include <stdio.h>
FILE *output;
FILE **volatile escaped_output = &output;
static void *worker(void *unused) {
  fprintf(output, "message: %s (%d)\n", "hello", 7);
  return 0;
}
int main(void) {
  (void)escaped_output; /* Keep the address-retaining global observable. */
  output = tmpfile();
  if (!output) return 0;
  pthread_t t;
  if (pthread_create(&t, 0, worker, 0)) return 0;
  fprintf(output, "message: %s (%d)\n", "world", 8);
  pthread_join(t, 0);
  return 0;
}
