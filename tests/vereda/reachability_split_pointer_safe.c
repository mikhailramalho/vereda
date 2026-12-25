// Two tests of the same pointer agree, however far apart.
// RUN: -m32 --property unreach-call --incremental-bmc
// RUN: -m64 --property unreach-call --incremental-bmc
// EXPECT: exclude all error calls$
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
    set(1);
}
int main(void) {
  int turns = __VERIFIER_nondet_int();
  work(turns ? &cell : 0);
  work(0);
  work(&cell);
  return 0;
}
