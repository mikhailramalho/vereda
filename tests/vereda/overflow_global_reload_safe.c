// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: No overflow check is left

#include <limits.h>

int count;
volatile int sink;

void update(void) { sink = count; }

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
