// RUN: -m64 --unwind 4 --termination --prune-const-writes
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Going past an inline asm proves nothing about the loop around it: this one
// reads 1 on every iteration and never ends (#1368).
static unsigned long reg = 1;

int main(void) {
  for (;;) {
    unsigned long v;
    __asm__ __volatile__("movq %1, %0" : "=r"(v) : "m"(reg));
    if (v == 0)
      break;
  }
  return 0;
}
