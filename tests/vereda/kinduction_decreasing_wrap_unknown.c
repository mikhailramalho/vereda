// RUN: -m32 --k-induction --max-k-step 4 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 4 --no-summarize-array-loops
// EXPECT: Dropped loop invariant candidate
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Unsigned arithmetic is defined. The proposed signed distance eventually
// crosses INT_MAX and must not hide the reachable violation after the loop.
extern void reach_error(void);
int main(void) {
  int i = 0;
  unsigned k = 0;
  while (i < 1073741825) {
    k -= 2;
    ++i;
  }
  if (k == 2147483646u)
    reach_error();
}
