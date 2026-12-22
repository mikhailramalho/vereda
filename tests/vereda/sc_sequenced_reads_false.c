// RUN: -m32 --unwind 7
// RUN: -m64 --unwind 7
// EXPECT: ^VERIFICATION FAILED$
// The worker reads a heap array through a pointer that main stored before
// the spawn. Every store a read can observe precedes it in one sequence, so
// the read takes the last one without an SC source clock. Six elements
// can sum to 6.
#include <pthread.h>
#include <stdlib.h>

#ifdef VEREDA_NATIVE
static int __VERIFIER_nondet_int(void) { return 6; }
static unsigned __VERIFIER_nondet_uint(void) { return 1; }
static void __VERIFIER_assert(int c) { if (!c) _Exit(42); }
#else
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
#endif

unsigned *A;
unsigned sum;
int N;

void *worker(void *arg) {
  for (int i = 0; i < N; i++)
    sum = sum + A[i];
  return arg;
}

int main(void) {
  N = __VERIFIER_nondet_int();
  if (N < 0 || N > 6) return 0;
  A = malloc(sizeof(unsigned) * (N ? N : 1));
  if (!A) return 0;
  unsigned expected = 0;
  for (int i = 0; i < N; i++) {
    A[i] = __VERIFIER_nondet_uint();
    expected += A[i];
  }
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  __VERIFIER_assert(N < 6 || sum != 6);
  free(A);
  return 0;
}
