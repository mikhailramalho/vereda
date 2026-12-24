// Only a loop where s denotes the file-scope object can name it. A local
// typedef, enumerator, static object, or variable a goto jumps over hides it,
// though debug information lacks some of these. A local of a block the loop
// is not in does not.
// RUN: -m32 --k-induction --max-k-step 4 --property unreach-call --witness - --no-scalar-reachability
// RUN: -m64 --k-induction --max-k-step 4 --property unreach-call --witness - --no-scalar-reachability
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: value: "\(s == 0ULL\)"
// EXPECT: function: "seen"
// EXPECT: function: "seen_after_block"
// EXPECT-NOT: function: "hidden
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned s;
static void touch(void) {
  if (s != 0)
    ++s;
  if (s != 0)
    reach_error();
}
static void seen(void) {
  while (__VERIFIER_nondet_uint())
    touch();
}
typedef struct {
  int s;
} neighbour;
static void seen_after_block(void) {
  {
    unsigned s = 1;
    if (s)
      touch();
  }
  while (__VERIFIER_nondet_uint())
    touch();
}
static void hidden_by_typedef(void) {
  typedef int s;
  while (__VERIFIER_nondet_uint())
    touch();
}
static void hidden_by_enumerator(void) {
  enum { s = 5 };
  while (__VERIFIER_nondet_uint())
    touch();
}
static void hidden_by_static(void) {
  static int s;
  while (__VERIFIER_nondet_uint())
    touch();
}
static void hidden_by_skipped_local(void) {
  goto loop;
  int s;
loop:
  while (__VERIFIER_nondet_uint())
    touch();
}
int main(void) {
  seen();
  seen_after_block();
  hidden_by_typedef();
  hidden_by_enumerator();
  hidden_by_static();
  hidden_by_skipped_local();
}
