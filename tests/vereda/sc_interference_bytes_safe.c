// RUN: --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A symbolic byte write must supersede part of the earlier whole-word store.
#include <pthread.h>
#include "../concurrency_native.h"

unsigned word;
int index_byte;
void *worker(void *arg) {
  ((unsigned char *)&word)[index_byte] = 7;
  return 0;
}

int main(void) {
  pthread_t t;
  index_byte = __VERIFIER_nondet_int();
  __VERIFIER_assume(index_byte >= 0 && index_byte < 4);
  word = 0x02020202;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  unsigned char *bytes = (unsigned char *)&word;
  if (bytes[index_byte] != 7 || bytes[3 - index_byte] != 2) reach_error();
  return 0;
}
