// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdio.h>
extern void __VERIFIER_assert(int);
static int shared = 7;

static void *reader(void *arg) {
  int x = shared;
  (void)x;
  return 0;
}

int main(int argc, char **argv) {
  pthread_t t;
  if (argc != 3) return 0;
  int r = sscanf(argv[1], "%d", &shared);
  int x = 19;
  int again = sscanf(argv[1], "%d", &x);
  __VERIFIER_assert(r == again && r >= -1 && r <= 1);
  __VERIFIER_assert(r == 1 ? shared == x : (shared == 7 && x == 19));
  pthread_create(&t, 0, reader, 0);
  pthread_join(t, 0);
  return 0;
}
