/* Self-deadlock: a spinlock is not recursive. */
#include <pthread.h>
pthread_spinlock_t sl;
int main(void)
{
  pthread_spin_init(&sl, 0);
  pthread_spin_lock(&sl);
  pthread_spin_lock(&sl);
  return 0;
}
// Imported from ESBMC regression/esbmc-unix/github_6478-spinlock_fail
// RUN: --deadlock-check
// EXPECT: ^VERIFICATION FAILED$
// Vereda: unmet EXPECT: ^VERIFICATION FAILED$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
