// RUN: -m32 --max-k-step=1 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: -m32 --max-k-step=1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --memory-cleanup-check --prune-const-writes
// RUN: -m64 --max-k-step=1 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// RUN: -m64 --max-k-step=1 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --memory-cleanup-check --prune-const-writes
// EXPECT: Memory safety follows from fixed stack or local global objects
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION UNKNOWN
extern int __VERIFIER_nondet_int(void);
static volatile unsigned value;
static volatile unsigned char bytes[8] = {1, 2, 3};
static unsigned step(unsigned x) {
  bytes[4] = (unsigned char)x;
  return value + bytes[4];
}
int main(void) {
  do { value = step(value); } while (__VERIFIER_nondet_int());
  return 0;
}
// Vereda: unmet EXPECT: Memory safety follows from fixed stack or local global objects
// MODE: FUTURE
// Vereda: verdict UNKNOWN
