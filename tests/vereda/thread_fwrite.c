// RUN: --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --ub-data-race-check --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdio.h>

static char data[5] = "abcd";

static void *writer(void *unused) {
  data[4] = 'x';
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
