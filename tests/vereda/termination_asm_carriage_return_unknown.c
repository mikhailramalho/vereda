// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: inline assembly at
// The assembler ends a statement at a carriage return, so the jump after
// this one is a statement of its own and the asm is refused (#1368).
int main(void) {
  unsigned long x = 1, y;
  for (int i = 0; i < 8; i++)
    __asm__ __volatile__("mov %1,%0\rjmp 1f\r1:" : "=r"(y) : "r"(x));
  return 0;
}
