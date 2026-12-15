// INT64_MIN at a summary entry still needs a legal C constant. The
// later array choice remains existential in the partial violation sequence;
// a return waypoint always constrains the next visit to its source site.
// RUN: --property unreach-call --witness -
// EXPECT: entry_type: "violation_sequence"
// EXPECT: value: "\\\\result == -9223372036854775807 - 1"
// EXPECT: VERIFICATION FAILED
extern void reach_error(void);
extern long __VERIFIER_nondet_long(void);
int main(void) {
  long v[2];
  for (int i = 0; i < 2; i++)
    v[i] = __VERIFIER_nondet_long();
  if (v[0] == -9223372036854775807L - 1 && v[1] == 5)
    reach_error();
  return 0;
}
