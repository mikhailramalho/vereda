#include <pthread.h>

static int setup[3];

static void initialize(int *p, int value) {
  *p = value;
}

static void *worker(void *unused) {
  if (setup[2] == 3) {
    int *p = 0;
    *p = 1;
  }
  return 0;
}

int main(void) {
  pthread_t ids[3];
  for (int i = 0; i < 3; ++i)
    initialize(&setup[i], i + 1);
  for (int i = 0; i < 3; ++i)
    pthread_create(&ids[i], 0, worker, 0);
  return 0;
}
