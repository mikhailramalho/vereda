// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
#include <pthread.h>
#include "../concurrency_native.h"
// Numeric/partial corruption must never manufacture an occurrence identity.
void *worker(void *p) { return 0; }
int main(void) {
  pthread_t id[2];
  for (int i=0;i<2;i++) pthread_create(&id[i],0,worker,0);
#ifndef VEREDA_NATIVE
  ((unsigned char*)&id[1])[0]=1;
#endif
  for (int i=0;i<2;i++) pthread_join(id[i],0);
  return 0;
}
