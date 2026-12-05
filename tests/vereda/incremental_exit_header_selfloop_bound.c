// RUN: --incremental-bmc --max-k-step 1 --no-summarize-array-loops
// EXPECT: ^VERIFICATION UNKNOWN: no verdict up to bound 1$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
volatile unsigned counter;
int main(void) {
  do {
    ++counter;
  } while (counter < 2);
}
