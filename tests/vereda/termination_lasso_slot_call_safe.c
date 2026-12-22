// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --incremental-bmc --max-k-step 8 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$

// On the first return only cursor has changed. Replaying the previous
// pointee would miss the next call's read of second.
unsigned first = 1, second = 0;
unsigned *cursor = &first;
unsigned **link = &cursor;
static unsigned step(unsigned *p) {
  cursor = &second;
  return *p;
}
int main(void) {
  while (step(*link)) {}
  return 0;
}
