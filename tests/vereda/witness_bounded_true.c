// Without unwinding assertions, TRUE holds only up to the bound, so it gets
// no correctness witness.
// RUN: --unwind 1 --no-unwinding-assertions --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: entry_type
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    if (x == 4)
      reach_error();
    x += 2;
  }
  return 0;
}
