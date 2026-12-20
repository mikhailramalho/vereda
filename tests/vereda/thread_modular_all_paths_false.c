// RUN: --k-induction --property-file %S/properties/no-overflow.prp -DFAIL_MAIN=0
// RUN: --k-induction --property-file %S/properties/no-overflow.prp -DFAIL_MAIN=1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <pthread.h>
#include <limits.h>
static int value = INT_MAX;
static void *first(void *arg) { return 0; }
static void *second(void *arg) {
  if (!FAIL_MAIN) value = value + 1;
  return 0;
}
int main(void) {
  pthread_t a, b;
  pthread_create(&a, 0, first, 0);
  pthread_create(&b, 0, second, 0);
  if (FAIL_MAIN) value = value + 1;
  pthread_join(a, 0);
  pthread_join(b, 0);
  return 0;
}
