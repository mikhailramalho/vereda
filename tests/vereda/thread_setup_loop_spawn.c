// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Checking bound k = [2-9]
#include <pthread.h>
#include <assert.h>

static void *worker(void *unused) { return 0; }

int main(void) {
  pthread_t ids[3];
  for (int i = 0; i < 3; ++i)
    pthread_create(&ids[i], 0, worker, 0);
  assert(0);
}
