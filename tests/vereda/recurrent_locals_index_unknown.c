// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// The write is past the end of the member array, though inside the struct.
struct state { int cells[2], go; };
int main(void) {
  struct state s;
  s.go = 1;
  while (s.go)
    s.cells[2] = 1;
  return 0;
}
