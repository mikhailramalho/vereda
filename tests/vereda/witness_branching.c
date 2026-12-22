// Symbolic conditions keep branching waypoints at their statement keywords.
// Only the deciding operand of && and || counts. InstCombine reverses the
// first if to x == 5; its selected edge must still say false. Both loop
// directions and both nested-if outcomes occur. The do-while, concrete
// loop and final if around reach_error have no branching waypoints.
// RUN: --unwind 18 --no-summarize-array-loops --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: value: "false"(\n.*){2}\n +line: 28\n +column: 3\n
// EXPECT: value: "true"(\n.*){2}\n +line: 32\n +column: 3\n
// EXPECT: value: "false"(\n.*){2}\n +line: 32\n +column: 3\n
// EXPECT: value: "false"(\n.*){2}\n +line: 33\n +column: 5\n
// EXPECT: value: "true"(\n.*){2}\n +line: 33\n +column: 5\n
// EXPECT: value: "true"(\n.*){2}\n +line: 43\n +column: 3\n
// EXPECT: value: "false"(\n.*){2}\n +line: 43\n +column: 3\n
// EXPECT: value: "true"(\n.*){2}\n +line: 44\n +column: 3\n
// EXPECT-NOT: type: "branching"(\n.*){5}\n +line: (41|52|54|34|45|46)\n
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: type: "target"
// EXPECT-NOT: (type: "branching"[\s\S]*){10}
// EXPECT: (type: "branching"[\s\S]*){9}
// The violation selects two while iterations and one for iteration.
// The bits select false then true for the nested condition. The tail call
// keeps the compound if ahead of a function-return waypoint in the witness.
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  int x = __VERIFIER_nondet_int();
  if (x != 5)
    return 0;
  unsigned limit = __VERIFIER_nondet_uint() & 3u;
  unsigned i = 0, bits = 0;
  while (i < limit) {
    if (__VERIFIER_nondet_int() &&
        __VERIFIER_nondet_int())
      bits |= 1u << i;
    else
      bits |= 1u << (i + 4);
    ++i;
  }
  unsigned d = __VERIFIER_nondet_uint() & 1u;
  do ++d; while (d < 2);
  unsigned end = __VERIFIER_nondet_uint() & 3u, j = 0;
  for (; j < end; ++j) {}
  if (__VERIFIER_nondet_int() &&
      (__VERIFIER_nondet_int() ||
       __VERIFIER_nondet_int()))
    bits |= 0x100u;
  else
    bits |= 0x200u;
  unsigned tail = __VERIFIER_nondet_uint();
  unsigned concrete = 0;
  while (concrete < 16)
    ++concrete;
  if (i == 2 && j == 1 && bits == 0x112u && tail == 7)
    reach_error();
  return 0;
}
