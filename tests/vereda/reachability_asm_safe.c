// An asm that names no scalar leaves it alone; one that names it may write it.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
static int s;
static void check(void) {
  if (s)
    reach_error();
}
int main(void) {
  while (1) {
    __asm__ volatile("nop" ::: "memory");
    check();
    s = 0;
  }
}