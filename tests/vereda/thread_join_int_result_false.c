// RUN: -m32 --property-file %S/properties/no-overflow.prp
// RUN: -m64 --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION FAILED$
#include "../thread_result_native.h"

extern unsigned __VERIFIER_nondet_uint(void);
#ifdef VEREDA_NATIVE
unsigned __VERIFIER_nondet_uint(void) { return 100000000; }
#endif

// Each worker returns an integer disguised as a pointer.
void *part(void *arg) {
  unsigned extra = __VERIFIER_nondet_uint();
  if (extra > 100000000) extra = 0;
  return (void *)(long)(*(int *)arg + extra);
}

int main(void) {
  pthread_t t[2];
  int base = 1000000000, sum = 0;
  for (int i = 0; i < 2; i++) pthread_create(&t[i], 0, part, &base);
  for (int i = 0; i < 2; i++) {
    void *r;
    pthread_join(t[i], &r);
    sum = sum + (int)(long)r;
  }
  return sum > 0;
}
