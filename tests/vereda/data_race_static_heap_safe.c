// Pre-spawn heap allocation and indexed initialization followed by read-only
// workers is proved race-free statically using sound points-to (#15).
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
#include <pthread.h>
#include <stdlib.h>

extern int __VERIFIER_nondet_int(void);

int *arr;
int n;

static void *reader1(void *arg) {
  (void)arg;
  int sum = 0;
  for (int i = 0; i < n; ++i)
    sum += arr[i];
  (void)sum;
  return 0;
}

static void *reader2(void *arg) {
  (void)arg;
  int sum = 0;
  for (int i = 0; i < n; ++i)
    sum += arr[i];
  (void)sum;
  return 0;
}

int main(void) {
  n = __VERIFIER_nondet_int();
  if (n < 1 || n > 100)
    return 0;
  arr = malloc((size_t)n * sizeof(int));
  if (!arr)
    return 0;
  for (int i = 0; i < n; ++i)
    arr[i] = i;
  pthread_t t1, t2;
  pthread_create(&t1, 0, reader1, 0);
  pthread_create(&t2, 0, reader2, 0);
  pthread_join(t1, 0);
  pthread_join(t2, 0);
  return 0;
}
