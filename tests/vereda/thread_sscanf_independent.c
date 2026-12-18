// EXPECT: ^VERIFICATION FAILED$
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
  int x;
  if (sscanf(argv[1], "%d", &shared) == 1 && sscanf(argv[2], "%d", &x) == 1)
    __VERIFIER_assert(shared != 11 || x != -4);
  pthread_create(&t, 0, reader, 0);
  pthread_join(t, 0);
  return 0;
}
