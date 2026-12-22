// RUN: --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --ub-data-race-check --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
  pthread_create(&t, 0, reader, 0);
  sscanf("not a number", "%d", &shared);
  pthread_join(t, 0);
  return 0;
}
