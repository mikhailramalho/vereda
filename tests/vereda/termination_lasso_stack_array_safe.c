// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --incremental-bmc --max-k-step 8 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// The index repeats after two steps, but the second element reaches zero.
int main(void) {
  unsigned a[2];
  a[0] = 1;
  a[1] = 3;
  unsigned i = 0;
  while (a[i & 1]) {
    a[i & 1] = (a[i & 1] + i) & 3;
    i ^= 1;
  }
  return 0;
}
