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
  int r = sscanf(" -43", "%d", &shared);
  pthread_create(&t, 0, reader, 0);
  pthread_join(t, 0);
  __VERIFIER_assert(r == 1 && shared == -43);
  __VERIFIER_assert(sscanf("x", "%d", &shared) == 0 && shared == -43);
  __VERIFIER_assert(sscanf("", "%d", &shared) == EOF && shared == -43);
  return 0;
}
