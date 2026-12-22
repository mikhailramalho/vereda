// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The step comes from a table the loop only reads, and keeps pos even forever.
unsigned table[3] = {3, 1, 2};
unsigned pos = 0;
int main(void) {
  while (pos != table[0])
    pos = (pos + table[2]) & 3;
  return 0;
}
