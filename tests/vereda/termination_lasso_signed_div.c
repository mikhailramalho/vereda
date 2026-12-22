// RUN: --unwind 4 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// The checked walk must retain the signed quotient across the call.
int step(int x) { return 8 - x / 3; }
int main(void) {
  int x = 7;
  while (x > 0)
    x = step(x);
}
