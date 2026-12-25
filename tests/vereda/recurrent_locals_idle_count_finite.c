// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// The twin of recurrent_locals_idle_count_false.c whose loop ends by a copy
// of the count, after more turns than are walked.
struct state { unsigned count, copy; int go; };
static void add(unsigned *place, unsigned value) { *place += value; }
static int low(unsigned *place) { return *place < 1000; }
int main(void) {
  struct state s;
  s.count = 0;
  s.copy = 0;
  s.go = 1;
  while (s.go) {
    add(&s.count, 1);
    add(&s.copy, s.count);
    s.go = low(&s.copy);
  }
  return 0;
}
