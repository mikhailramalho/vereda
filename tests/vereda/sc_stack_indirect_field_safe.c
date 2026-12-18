// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL
#include <pthread.h>
#include "../concurrency_native.h"
#include <stddef.h>
struct record { int value; pthread_mutex_t lock; int key; };
struct args { int *interior; };

void *worker(void *arg) {
  struct record *r = (struct record *)((char *)((struct args *)arg)->interior - offsetof(struct record, key));
  pthread_mutex_lock(&r->lock);
  r->value = 7;
  pthread_mutex_unlock(&r->lock);
  return 0;
}
__attribute__((noinline)) void publish(struct args *a, struct record *r) {
  a->interior = &r->key;
}
int main(void) {
  struct record r;
  volatile struct record private_record;
  pthread_t t;
  r.value = 4;
  r.key = 3;
  private_record.value = 9;
  pthread_mutex_init(&r.lock, 0);
  struct args a;
  publish(&a, &r);
  pthread_create(&t, 0, worker, &a);
  pthread_join(t, 0);
  pthread_mutex_destroy(&r.lock);
  if (r.value != 7 || private_record.value != 9) reach_error();
}
