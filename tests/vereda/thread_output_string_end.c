// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^TRUE$
#define INDEX 3
#include "thread_output_bytes.h"

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, writer, 0);
  fprintf(stderr, "%s", data);
  printf("name=%s, id=%d", data, 1);
  pthread_join(t, 0);
  return 0;
}
