// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 7
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL

#include <limits.h>

int count;
volatile int sink;

void reset(int *p) { *p = INT_MIN; }
void update(void) { reset(&count); }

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
