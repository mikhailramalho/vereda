// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// On little-endian targets the second byte resets the counter at 256.
// A store at a nonzero offset must still count against the enclosing cell.
int main(void) {
  unsigned *cell = __builtin_alloca(sizeof(unsigned));
  *cell = 0;
  while (*cell != 256) {
    ++*cell;
    ((unsigned char *)cell)[1] = 0;
  }
  return 0;
}
