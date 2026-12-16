// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Reader sources are 0, 1, 2. Native runs the reader first, forcing 0.
#include <pthread.h>
#include "../concurrency_native.h"
int x = 0;
void *writer(void *a) { x = 1; x = 2; return 0; }
void *reader(void *a) { int v = x; if (v != 0 && v != 1 && v != 2) reach_error(); return 0; }
int main(void) { pthread_t a,b; pthread_create(&a, 0, reader, 0); pthread_create(&b, 0, writer, 0);
 pthread_join(a, 0); pthread_join(b, 0); }

