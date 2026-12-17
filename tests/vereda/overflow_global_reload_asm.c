// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL

#include <limits.h>

int count;
volatile int sink;

void update(void) { __asm__ volatile("movl $-2147483648, count(%%rip)" : : : "memory"); }

void run(int limit) {
  while (count < limit) {
    ++count;
    update();
    sink = count - 1;
  }
}

int main(void) {
  count = 0;
  run(INT_MAX);
}
