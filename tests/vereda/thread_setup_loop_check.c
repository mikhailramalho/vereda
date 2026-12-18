// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Checking bound k = 1$
// EXPECT-NOT: Checking bound k = [2-9]
#include <assert.h>
#include <pthread.h>

static void *worker(void *unused) { return 0; }

int main(void) {
  pthread_t id;
  for (int i = 0; i < 4; ++i)
    assert(i != 2);
  pthread_create(&id, 0, worker, 0);
  return 0;
}
