// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^VERIFICATION SUCCESSFUL$
// SIG_IGN is no address the program computed: the lock guards data.
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
typedef void (*handler_t)(int);
struct node { int *value; };
static int data;
static struct node node, *head;
static handler_t handler;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static void work(int n) { (void)n; }
static void *worker(void *arg) {
  (void)arg;
  pthread_mutex_lock(&lock);
  ++*head->value;
  pthread_mutex_unlock(&lock);
  return (void *)1;
}
int main(void) {
  pthread_t t;
  head = &node;
  node.value = &data;
  if (__VERIFIER_nondet_int())
    handler = SIG_IGN;
  handler = work;
  pthread_create(&t, 0, worker, 0);
  pthread_mutex_lock(&lock);
  ++*head->value;
  pthread_mutex_unlock(&lock);
  if (handler == SIG_IGN)
    abort();
  pthread_join(t, 0);
  return 0;
}
