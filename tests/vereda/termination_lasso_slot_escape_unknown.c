// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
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
