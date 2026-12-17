// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <string.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
char buffer[3] = "xx";
void *worker(void *unused) {
  strcpy(buffer, "a");
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if (buffer[0] != 'a' || buffer[1] != 0) reach_error();
}
