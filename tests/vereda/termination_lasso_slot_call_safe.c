// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m64 --property termination --incremental-bmc --max-k-step 8
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$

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
