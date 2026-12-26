// RUN: -m64 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// The immediate completes the name of a global absent from the operands.
extern void reach_error(void);
static int slot42;
int main(void) {
  __asm__ volatile("movl $1, slot%c0(%%rip)" : : "i"(42) : "memory");
  if (slot42 == 1)
    reach_error();
  return 0;
}
