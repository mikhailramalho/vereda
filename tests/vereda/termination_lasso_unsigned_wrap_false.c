// RUN: -m32 --unwind 6 --termination --prune-const-writes
// RUN: -m64 --unwind 6 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Unsigned wrapping is defined; each operation crosses its unsigned bound.
int main(void) {
  unsigned x = 0;
  while (1) {
    x = x - 1;
    x = x * 2;
    x = x + 2;
  }
}
