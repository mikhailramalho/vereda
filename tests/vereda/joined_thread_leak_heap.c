// RUN: -m32 --memory-leak-check --no-reachable-memory-leak --no-assertions --incremental-bmc --k-step 2
// RUN: -m64 --memory-leak-check --no-reachable-memory-leak --no-assertions --incremental-bmc --k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>
static void *root;
static void *worker(void *arg) { (void)arg; *(void **)arg = malloc(16); return 0; }
int main(void) {
 pthread_t t;
 void **box = malloc(sizeof *box); if (!box) return 0; *box = 0;
 pthread_create(&t, 0, worker, box);
 pthread_join(t, 0);
 root = box;
 return 0;
}
