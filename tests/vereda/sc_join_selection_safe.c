// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "../thread_result_native.h"

int keys[2] = {3, 7};
void *worker(void *arg) {
  for (int i = 0; i < 2; ++i)
    if (keys[i] == *(int *)arg) return &keys[i];
  return 0;
}

int main(void) {
  pthread_t a, b;
  int first = 3, second = 7;
  void *x, *y;
  pthread_create(&a, 0, worker, &first);
  pthread_create(&b, 0, worker, &second);
  pthread_join(b, &y);
  pthread_join(a, &x);
  if (x != &keys[0] || y != &keys[1] || *(int *)y != 7) reach_error();
}
