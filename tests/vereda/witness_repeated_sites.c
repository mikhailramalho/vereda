// --witness gives each pass of a loop its own waypoints at the same call and
// branch sites: the nondet value is 9, 2, then 7, the only digits that make
// s 937, and the if (v > 5) goes true, false, true. Pins the content (#559).
// RUN: --unwind 4 --witness -
// EXPECT: ^  content:\n  - segment:\n    - waypoint:\n        type: "branching"\n        action: "follow"\n        constraint:\n          value: "true"\n        location:\n          file_name: "\S*witness_repeated_sites\.c"\n          line: 12\n          column: 3\n          function: "main"\n  - segment:\n    - waypoint:\n        type: "function_return"\n        action: "follow"\n        constraint:\n          value: "\\\\result == 9"\n          format: "acsl_expression"\n        location:\n          file_name: "\S*witness_repeated_sites\.c"\n          line: 13\n          function: "main"\n  - segment:\n    - waypoint:\n        type: "branching"\n        action: "follow"\n        constraint:\n          value: "false"\n        location:\n          file_name: "\S*witness_repeated_sites\.c"\n          line: 14\n          column: 5\n          function: "main"\n  - segment:\n    - waypoint:\n        type: "branching"\n        action: "follow"\n        constraint:\n          value: "true"\n        location:\n          file_name: "\S*witness_repeated_sites\.c"\n          line: 16\n          column: 5\n          function: "main"\n  - segment:\n    - waypoint:\n        type: "branching"\n        action: "follow"\n        constraint:\n          value: "true"\n        location:\n          file_name: "\S*witness_repeated_sites\.c"\n          line: 12\n          column: 3\n          function: "main"\n  - segment:\n    - waypoint:\n        type: "function_return"\n        action: "follow"\n        constraint:\n          value: "\\\\result == 2"\n          format: "acsl_expression"\n        location:\n          file_name: "\S*witness_repeated_sites\.c"\n          line: 13\n          function: "main"\n  - segment:\n    - waypoint:\n        type: "branching"\n        action: "follow"\n        constraint:\n          value: "false"\n        location:\n          file_name: "\S*witness_repeated_sites\.c"\n          line: 14\n          column: 5\n          function: "main"\n  - segment:\n    - waypoint:\n        type: "branching"\n        action: "follow"\n        constraint:\n          value: "false"\n        location:\n          file_name: "\S*witness_repeated_sites\.c"\n          line: 16\n          column: 5\n          function: "main"\n  - segment:\n    - waypoint:\n        type: "branching"\n        action: "follow"\n        constraint:\n          value: "true"\n        location:\n          file_name: "\S*witness_repeated_sites\.c"\n          line: 12\n          column: 3\n          function: "main"\n  - segment:\n    - waypoint:\n        type: "function_return"\n        action: "follow"\n        constraint:\n          value: "\\\\result == 7"\n          format: "acsl_expression"\n        location:\n          file_name: "\S*witness_repeated_sites\.c"\n          line: 13\n          function: "main"\n  - segment:\n    - waypoint:\n        type: "branching"\n        action: "follow"\n        constraint:\n          value: "false"\n        location:\n          file_name: "\S*witness_repeated_sites\.c"\n          line: 14\n          column: 5\n          function: "main"\n  - segment:\n    - waypoint:\n        type: "branching"\n        action: "follow"\n        constraint:\n          value: "true"\n        location:\n          file_name: "\S*witness_repeated_sites\.c"\n          line: 16\n          column: 5\n          function: "main"\n  - segment:\n    - waypoint:\n        type: "branching"\n        action: "follow"\n        constraint:\n          value: "false"\n        location:\n          file_name: "\S*witness_repeated_sites\.c"\n          line: 12\n          column: 3\n          function: "main"\n  - segment:\n    - waypoint:\n        type: "target"\n        action: "follow"\n        location:\n          file_name: "\S*witness_repeated_sites\.c"\n          line: 22\n          column: 5\n          function: "main"\n$
// EXPECT: ^VERIFICATION FAILED$
extern void __assert_fail(const char *, const char *, unsigned, const char *);
void reach_error(void) { __assert_fail("0", "witness_repeated_sites.c", 3, "reach_error"); }
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int s = 0;
  for (int i = 0; i < 3; i++) {
    int v = __VERIFIER_nondet_int();
    if (v < 0 || v > 9)
      return 0;
    if (v > 5)
      s = s * 10 + v;
    else
      s = s * 10 + v + 1;
  }
  if (s == 937)
    reach_error();
  return 0;
}
