// The same with an update of the lock that one path leaves out.
// RUN: -m32 --property unreach-call --incremental-bmc
// RUN: -m64 --property unreach-call --incremental-bmc
// EXPECT-NOT: exclude all error calls
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static struct {
  char tag;
  int lock;
  struct {
    short count[3];
    unsigned mode;
  } in;
} dev = {7, 1, {{0, 4, 0}, 2}};
static void take(void) {
  if (dev.lock != 1 || dev.tag != 7)
    reach_error();
  dev.lock = 2;
}
static void drop(void) {
  if (dev.lock != 2 || dev.in.count[1] > 5)
    reach_error();
  if (__VERIFIER_nondet_int())
    dev.lock = 1;
}
int main(void) {
  while (__VERIFIER_nondet_int()) {
    take();
    dev.in.count[1] = __VERIFIER_nondet_int() ? 4 : 5;
    dev.in.mode = __VERIFIER_nondet_int();
    drop();
    unsigned i = __VERIFIER_nondet_int();
    if (i < 3 && dev.in.count[i])
      dev.in.count[2] = 1;
  }
  return 0;
}
