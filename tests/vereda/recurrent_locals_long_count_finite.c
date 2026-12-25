// RUN: --property termination --max-k-step 70010 --k-step 2
// EXPECT: ^TRUE$
// The helper ends the loop after 70000 turns. No state comes back, as the
// counter differs on every turn, so the search for one has nothing to solve.
unsigned count;
static void step(int *go) {
  if (++count == 70000)
    *go = 0;
}
int main(void) {
  int go = 1;
  while (go)
    step(&go);
  return 0;
}
