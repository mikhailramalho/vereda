// Clang emits the initialiser's s three times. They must not make up for the
// typedef, which debug information lacks and which hides the global.
// RUN: -m32 --k-induction --max-k-step 4 --property unreach-call --witness - --no-scalar-reachability
// RUN: -m64 --k-induction --max-k-step 4 --property unreach-call --witness - --no-scalar-reachability
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: value: .*s ==
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned s;
static void touch(void) {
  if (s != 0)
    ++s;
  if (s != 0)
    reach_error();
}
static void count(void) {
  int a[3] = {[0 ... 2] = ({ int s = 1; s; })};
  typedef int s;
  while (__VERIFIER_nondet_uint())
    touch();
}
int main(void) { count(); }
