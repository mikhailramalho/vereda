// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
#include <pthread.h>
#include <stdio.h>
static FILE *out;
static void *worker(void *u) {
  FILE *n = tmpfile();
  if (n) out = n;          /* races with main's read of out */
  return 0;
}
int main(void) {
  out = tmpfile();
  if (!out) return 0;
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  fprintf(out, "x %d\n", 1);
  pthread_join(t, 0);
  return 0;
}
