// An asm that names the scalar may write it.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
int s;
int main(void) {
  while (1) {
    __asm__ volatile("movl $1, s(%%rip)" ::: "memory");
    if (s)
      reach_error();
    s = 0;
  }
}
