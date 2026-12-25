// The pointer changes between its two tests.
// RUN: -m32 --property unreach-call --incremental-bmc --max-k-step 6
// RUN: -m64 --property unreach-call --incremental-bmc --max-k-step 6
// EXPECT-NOT: exclude all error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int lock = 1;
static int cell;
static void set(int now) {
  if (lock == now)
    reach_error();
  lock = now;
}
static void work(int *p) {
  _Bool there = p != 0;
  if (p)
    set(2);
  while (__VERIFIER_nondet_int())
    lock = lock;
  if (there)
    p = 0;
  else
    p = &cell;
  if (p)
    set(1);
}
int main(void) {
  int turns = __VERIFIER_nondet_int();
  work(turns ? &cell : 0);
  work(0);
  work(&cell);
  return 0;
}
