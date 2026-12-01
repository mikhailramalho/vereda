// RUN: --multi-property --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: accessed expired
// Locals used only while they live: a pointer to a local of the same
// block, one passed to a callee, a loop's local read in its own iteration,
// a compound literal in its block, and a pointer kept but never read after.
void set(int *x) { *x = 5; }
int main(void) {
  int sum = 0, *kept = 0;
  for (int i = 0; i < 3; i++) {
    int local = i;
    int *q = &local;
    set(q);
    sum += *q;
    kept = q;
  }
  {
    int *c = &(int){7};
    sum += *c;
  }
  (void)kept;
  return sum;
}
