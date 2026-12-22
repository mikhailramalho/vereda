// RUN: --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --ub-data-race-check --prune-const-writes
// EXPECT: ^FAILED CHECK: data-race$
#include <pthread.h>
#include <stdio.h>
static int shared = 7;

static void *reader(void *arg) {
  int x = shared;
  (void)x;
  return 0;
}

int main(int argc, char **argv) {
  pthread_t t;
  if (argc != 2) return 0;
  pthread_create(&t, 0, reader, 0);
  sscanf(argv[1], "%d", &shared);
  pthread_join(t, 0);
  return 0;
}
