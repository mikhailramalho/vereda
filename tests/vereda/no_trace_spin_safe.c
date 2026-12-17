// RUN: -m32 --property-file %S/properties/unreach-call.prp --unwind 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdatomic.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
atomic_int flag;
void *writer(void *arg) { atomic_store(&flag, 1); return 0; }
int main(void) {
  pthread_t thread;
  pthread_create(&thread, 0, writer, 0);
  while (!atomic_load(&flag)) { }
  pthread_join(thread, 0);
  if (atomic_load(&flag) != 1) reach_error();
  return 0;
}
