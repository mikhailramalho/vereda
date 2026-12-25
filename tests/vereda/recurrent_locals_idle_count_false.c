// RUN: --property termination --max-k-step 6
// EXPECT: ^FALSE_TERMINATION$
// The count grows on every turn, but nothing that decides where the program
// goes depends on it.
struct state { unsigned count, copy; int go; };
static void add(unsigned *place, unsigned value) { *place += value; }
int main(void) {
  struct state s;
  s.count = 0;
  s.copy = 0;
  s.go = 1;
  while (s.go) {
    add(&s.count, 1);
    add(&s.copy, s.count);
  }
  return 0;
}
