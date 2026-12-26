// RUN: -m32 --property unreach-call --witness - --incremental-bmc --max-k-step 1
// RUN: -m64 --property unreach-call --witness - --incremental-bmc --max-k-step 1
// EXPECT: Summarised
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: type: "target"
// EXPECT-NOT: unreplayed
extern void reach_error(void);
int main(void) {
  unsigned i = 0;
  for (;;) {
    if (++i == 100000)
      break;
  }
  reach_error();
}
