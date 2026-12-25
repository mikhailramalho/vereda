// A store of other bytes, or at a variable index, changes a field too.
// RUN: -m32 -DBYTES=1 --property unreach-call --incremental-bmc
// RUN: -m64 -DBYTES=0 --property unreach-call --incremental-bmc
// EXPECT-NOT: exclude all error calls
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static union {
  int whole;
  unsigned char byte[4];
} u;
static int a[4];
static void part(void) {
  if (u.whole)
    reach_error();
}
static void element(void) {
  if (a[2])
    reach_error();
}
int main(void) {
  unsigned i = __VERIFIER_nondet_int();
  if (BYTES) {
    u.byte[1] = 1;
    part();
  } else if (i < 4) {
    a[i] = 1;
    element();
  }
  return 0;
}
