// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^FALSE_TERMINATION$
// Each call creates a different array. Its address escapes to the caller.
unsigned first;
unsigned *cursor = &first;
static void escape(void) {
  unsigned next[1] = {1};
  cursor = next;
}
int main(void) {
  for (;;)
    escape();
}
