// The same with the stores where they leave the cells read alone.
// RUN: -m32 -DBYTES=1 --property unreach-call --incremental-bmc
// RUN: -m64 -DBYTES=0 --property unreach-call --incremental-bmc
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
    u.byte[1] = 0;
    part();
  } else if (i < 2) {
    a[i] = 1;
    element();
  }
  return 0;
}
