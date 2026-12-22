// RUN: -m32 --memory-leak-check --no-reachable-memory-leak --no-assertions --incremental-bmc --k-step 2
// RUN: -m64 --memory-leak-check --no-reachable-memory-leak --no-assertions --incremental-bmc --k-step 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>
static void *root;
static void *worker(void *arg) { (void)arg; return malloc(16); }
int main(void) {
 pthread_t t;
 pthread_create(&t, 0, worker, 0);
 void *p; pthread_join(t, &p); root = p;
 return 0;
}
