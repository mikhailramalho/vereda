// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each thread has its own value of a key. The destructor runs on the value of
// the thread that ends.
#include <threads.h>
#ifdef VEREDA_NATIVE
#include <stdlib.h>
static void reach_error(void) { _Exit(42); }
#else
extern void reach_error(void);
#endif
static tss_t key;
static int freed;
static void drop(void *p) { freed += *(int *)p; }
static int worker(void *arg) {
  static int four = 4;
  if (tss_get(key)) return 1;
  if (tss_set(key, &four) != thrd_success) return 2;
  return *(int *)tss_get(key);
}
int main(void) {
  thrd_t t;
  static int mine = 1;
  int r = 4;
  if (tss_create(&key, drop) != thrd_success) return 0;
  if (tss_set(key, &mine) != thrd_success) return 0;
  if (thrd_create(&t, worker, 0) != thrd_success) return 0;
  thrd_join(t, &r);
  int ok = *(int *)tss_get(key) == 1 && ((r == 4 && freed == 4) || r == 2);
  tss_delete(key);
  if (!ok) reach_error();
  return 0;
}
