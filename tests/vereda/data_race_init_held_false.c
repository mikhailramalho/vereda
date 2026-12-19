// RUN: --property-file %S/properties/no-data-race.prp --k-induction
// EXPECT-NOT: Static race check proved
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Initialising a mutex main still holds leaves main's later write
// unprotected; the static proof must not count it as locked. The
// threaded search does not model the double lock yet, so this stays UNKNOWN.
#include <pthread.h>
pthread_mutex_t m;
int x;
void *t(void *a) {
  pthread_mutex_lock(&m);
  x = 2;
  pthread_mutex_unlock(&m);
  return 0;
}
int main(void) {
  pthread_t id;
  pthread_mutex_lock(&m);
  pthread_mutex_init(&m, 0);
  pthread_create(&id, 0, t, 0);
  x = 1;
  pthread_mutex_unlock(&m);
  return 0;
}
