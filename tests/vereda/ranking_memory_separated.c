// RUN: -m32 -DCASE=0 --property termination --max-k-step 4
// RUN: -m64 -DCASE=0 --property termination --max-k-step 4
// RUN: -m32 -DCASE=1 --property termination --max-k-step 4
// RUN: -m64 -DCASE=1 --property termination --max-k-step 4
// RUN: -m32 -DCASE=2 --property termination --max-k-step 4
// RUN: -m64 -DCASE=2 --property termination --max-k-step 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
extern unsigned __VERIFIER_nondet_uint(void);
extern void *malloc(__SIZE_TYPE__);
extern void free(void *);
long cell = 1, other[8];
long *slot;
__attribute__((noinline)) static void run(void) {
  unsigned i = __VERIFIER_nondet_uint() & 7;
#if CASE == 0
  other[i] = 0;
#elif CASE == 1
  long *p = malloc(sizeof(other));
  if (!p) return;
  p[i] = 0;
  free(p);
#else
  if (!slot) return;
  slot[i] = 0;
#endif
  long x = 100;
  while (x > 0) x -= cell;
}
int main(void) {
#if CASE == 2
  slot = malloc(sizeof(other));
#endif
  run();
#if CASE == 2
  free(slot);
#endif
  return 0;
}
