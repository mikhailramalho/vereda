// EXPECT: ^VERIFICATION FAILED$
// A joined child assertion is now checked under the finite SC semantics.
#include <assert.h>
#include <pthread.h>
void *f(void *a) {
  assert(0);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, f, 0);
  pthread_join(t, 0);
  return 0;
}
