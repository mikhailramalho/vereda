// Each unit has its own names: worker.c sees the s defined here, except where
// a local type hides it.
// RUN: -m32 --k-induction --max-k-step 4 --property unreach-call --witness - --no-scalar-reachability
// RUN: -m64 --k-induction --max-k-step 4 --property unreach-call --witness - --no-scalar-reachability
// FILES: worker.c
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: value: "\(s == 0ULL\)"
// EXPECT: function: "seen"
// EXPECT-NOT: function: "hidden"
unsigned s;
extern void seen(void);
extern void hidden(void);
int main(void) {
  seen();
  hidden();
}
