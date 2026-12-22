// RUN: -m32 --max-k-step=1 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: -m64 --max-k-step=1 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Memory safety follows
static volatile unsigned char bytes[8];
static void step(void) { bytes[8] = 1; }
int main(void) { step(); return 0; }
