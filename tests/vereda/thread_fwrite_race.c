// RUN: --property no-data-race
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
#include <stdio.h>

static char data[5] = "abcd";

static void *writer(void *unused) {
  data[3] = 'x';
  return NULL;
}

int main(void) {
  pthread_t thread;
  if (pthread_create(&thread, NULL, writer, NULL))
    return 1;
  fwrite(data, 2, 2, stdout);
  pthread_join(thread, NULL);
  fprintf(stderr, "%d\n", data[0]);
  return 0;
}
