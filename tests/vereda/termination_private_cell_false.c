// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Unsigned arithmetic may wrap forever; promotion must preserve that fact.
int main(void) {
  unsigned *cell = __builtin_alloca(sizeof(unsigned));
  cell[0] = 0;
  while (cell[0] != 3)
    cell[0] += 2;
  return 0;
}
