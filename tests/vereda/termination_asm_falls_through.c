// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^SCEV bounds every loop and no function recurses$
// An inline asm of moves and bit tests runs to its end and goes on at the
// next instruction, so it hides no loop from the termination proof (#1368).
// What it reads is unknown, which the counted loop does not depend on.
static unsigned long reg = 5;

static unsigned long read_reg(void) {
  unsigned long v;
  __asm__ __volatile__("movq %1, %0" : "=r"(v) : "m"(reg));
  return v;
}

static int test_bit(long nr, const unsigned long *addr) {
  int old;
  __asm__ __volatile__("bt %2,%1\n\tsbb %0,%0" : "=r"(old) : "m"(*addr), "Ir"(nr));
  return old;
}

int main(void) {
  unsigned long sum = 0;
  for (int i = 0; i < 8; i++)
    sum += read_reg() + test_bit(i, &reg);
  return sum == 0;
}
