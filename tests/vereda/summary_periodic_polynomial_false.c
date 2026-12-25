// RUN: -m32 --property unreach-call --max-k-step 1 --witness -
// RUN: -m64 --property unreach-call --max-k-step 1 --witness -
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: type: "target"
extern void reach_error(void);
int main(void) {
  unsigned x = 0, y = 0;
  for (;;) {
    if (x * ~x != y + x)
      reach_error();
    ++x;
    y -= 2 * x;
  }
}
