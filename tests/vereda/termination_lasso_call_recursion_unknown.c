// RUN: -m32 --property termination --unwind 4
// RUN: -m64 --property termination --unwind 4
// EXPECT-NOT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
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
