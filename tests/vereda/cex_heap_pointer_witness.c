// Heap-copy names belong only to the text counterexample, not YAML waypoints.
// RUN: --unwind 2 --force-malloc-success --witness -
// RUN: -m32 --unwind 2 --force-malloc-success --witness -
// EXPECT: ^  q = p;$
// EXPECT: entry_type: "violation_sequence"
// EXPECT: type: "target"
// EXPECT-NOT: value: "q == p"
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
extern void __assert_fail(const char *, const char *, unsigned, const char *);
void reach_error(void) {
  __assert_fail("0", "cex_heap_pointer_witness.c", 14, "reach_error");
}
int main(void) {
  int input = __VERIFIER_nondet_int();
  int *p = malloc(sizeof *p);
  int *q = p;
  if (input == 7 && q == p)
    reach_error();
}
