// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// The loop ends because a byte of the field is written through a pointer of
// another type: the fields are no separate scalars.
struct state { int n, other; };
static void clear(char *byte) { *byte = 0; }
int main(void) {
  struct state s;
  s.n = 1;
  while (s.n)
    clear((char *)&s.n);
  return 0;
}
