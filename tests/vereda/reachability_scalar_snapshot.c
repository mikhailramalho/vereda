// RUN: --property unreach-call --incremental-bmc --max-k-step 1
// EXPECT-NOT: Invariant global loads exclude
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
int phase;
int main(void) {
  int old = phase;
  phase = 1;
  if (old != 1)
    reach_error();
}
