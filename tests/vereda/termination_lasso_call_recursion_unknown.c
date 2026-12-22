// RUN: -m32 --unwind 4 --termination --prune-const-writes
// RUN: -m64 --unwind 4 --termination --prune-const-writes
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The run never ends, but the repeated-state proof takes no recursive
// callee: the walker cuts recursion at the bound (#1372).
unsigned depth;
static void down(unsigned n) {
  if (n)
    down(n - 1);
  depth = n;
}
int main(void) {
  while (1)
    down(2);
}
