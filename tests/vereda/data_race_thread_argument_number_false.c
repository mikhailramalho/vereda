// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: Static race check
// This declaration of pthread_create passes the argument as a number, so
// no pointer reaches the worker's parameter in the IR. The pointer graph
// took that for a parameter pointing nowhere and the static proof accepted
// the race on x. The walker refuses the signature.
typedef unsigned long pthread_t;
int pthread_create(pthread_t *, const void *, void *(*)(void *), unsigned long);
int pthread_join(pthread_t, void **);
static int x;
static void *worker(void *a) {
  *(int *)a = 2;
  return 0;
}
int main(void) {
  pthread_t w;
  pthread_create(&w, 0, worker, (unsigned long)&x);
  x = 1;
  pthread_join(w, 0);
  return x;
}
