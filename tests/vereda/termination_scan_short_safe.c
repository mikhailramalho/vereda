// From #1780
// RUN: -m32 --unwind 1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// The source increment reaches the backedge through a short-circuit phi.
int main(void) {
  char text[] = "abcde";
  char *p = text;
  unsigned n = 4;
  while (n && *p++)
    --n;
  return 0;
}
