// RUN: --k-induction --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <pthread.h>
#include <limits.h>
static void *writer(void *arg) {
  *(int *)arg = INT_MAX;
  return 0;
}
static void *reader(void *arg) {
  volatile int result = *(int *)arg + 1;
  return 0;
}
int main(void) {
  int value = 0;
  pthread_t a, b;
  pthread_create(&a, 0, writer, &value);
  pthread_join(a, 0);
  pthread_create(&b, 0, reader, &value);
  pthread_join(b, 0);
  return 0;
}
