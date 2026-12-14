// From #1780
// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
// The source increment reaches the backedge through a short-circuit phi.
int main(void) {
  char text[] = "abcde";
  char *p = text;
  unsigned n = 4;
  while (n && *p++)
    --n;
  return 0;
}
