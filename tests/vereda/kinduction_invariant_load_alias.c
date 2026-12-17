// RUN: --property unreach-call --k-induction --max-k-step 3
// EXPECT-NOT: Invariant global loads exclude
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
int value = 4;
void change(int *out) { *out = 5; }
int main(void) {
  change(&value);
  if (value != 4)
    reach_error();
}
