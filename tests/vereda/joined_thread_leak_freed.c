// RUN: -m32 --memory-leak-check --no-reachable-memory-leak --no-assertions --incremental-bmc --k-step 2
// RUN: -m64 --memory-leak-check --no-reachable-memory-leak --no-assertions --incremental-bmc --k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>
static void *root;
static void *worker(void *arg) { (void)arg; void *p = malloc(16); free(p); return 0; }
int main(void) {
 pthread_t t;
 pthread_create(&t, 0, worker, 0);
 pthread_join(t, 0);
 return 0;
}
