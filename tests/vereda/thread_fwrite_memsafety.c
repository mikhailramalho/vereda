// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
#include <pthread.h>
#include <stdio.h>

static char data[5] = "abcd";

static void *writer(void *unused) {
  data[0] = 'x';
  return NULL;
}

int main(void) {
  pthread_t thread;
  if (pthread_create(&thread, NULL, writer, NULL))
    return 1;
  pthread_join(thread, NULL);
  fwrite(data, 2, 2, stdout);
  fprintf(stderr, "%d\n", data[0]);
  return 0;
}
