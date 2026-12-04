# Expectations only ESBMC's output matches

129 imported tests were FUTURE or KNOWNBUG with Vereda giving the expected
verdict, kept there by some other expectation. In 46 of them every such
expectation matched output Vereda never prints:

- ESBMC's log lines: `Field-sensitive SSA splits N struct object(s)`,
  `Caching time: ... (removed N assertions)`, `Symex completed in`,
  `constant propagation gave up`, `No bug has been found in the base case`;
- its warnings: `not checking alignment ... packed struct`,
  `no definition for external symbol`, `No target candidate for function
  call`;
- its `CWE: CWE-N` tags;
- an expired temporary named by ESBMC's internal symbol
  (`` `main::$tmp::return_value$_f$1' ``);
- `__ESBMC_assert` messages with a quote, which the expectation writes as
  `.`, so the importer's check that drops such messages missed them;
- ESBMC's bare `assertion` after a line number, which the rule for
  `assertion <condition>` missed for want of a following space;
- alloca's block after its function returned (#849). ESBMC allocates it on
  its heap and reports an `invalidated-dynamic-object`; Vereda allocates it
  in the frame and reports `expired-pointer-dereference`, "accessed expired
  variable pointer", at the same line. The importer now translates the
  property and message in a test that calls alloca, keeping the status and
  line, and still expects "invalidated dynamic object" from a freed heap
  block, which Vereda reports in those words.

The importer now drops the others, as it drops ESBMC's VCC counts. Applying
it to the imported tests' headers changed 88 tests; re-marked with main at
27c8f70e, 60 went from FUTURE to CORE, 27 stay FUTURE for another unmet
expectation and one CORE test lost a CWE line. `Summarised N array loop(s)`
stays: Vereda prints it too, and there the counts differ.

Eight tests whose unmet expectation reads as ESBMC's wording are left
alone, since Vereda fails them for another reason: function_write_sscanf_fail
(array bounds, where ESBMC sees program code written), the three va_arg
tests (a NULL dereference, where ESBMC sees no va_start), github_133 and
github_1507 (object out of bounds, where ESBMC sees an array's upper bound),
shift_assign_count_type_fail (`ashr` for ESBMC's `lshr`) and
multi_property_same_position_asserts_pass (no per-property list).

## Property lists and counterexample values

Of the other tests with the right verdict, 35 expected entries of ESBMC's
per-property list and 27 values of its counterexample. 27 of them had
headers older than the importer's rewrites (`PASSED` for Vereda's `SUCCESS`,
`line 9` for `line +9`), now refreshed; one, github_10382, passes since. The
importer also kept ESBMC's column width when it renamed `PASSED`: one letter
longer, `SUCCESS` takes one space fewer.

For each property-list test, a check ESBMC lists but Vereda does not was
either folded or missing, told apart by running the check's kind where it
cannot fold. Folded: the passing assertion before a failing one (so Vereda
numbers the failing one `assertion.1` where ESBMC has `assertion.2`), an
overflow, division or float-conversion check under an assumption that
rules it out, argv's entries below argc, and in-bounds array and VLA
accesses. ESBMC also names the builtin a NULL dereference happens in
(`__c11_atomic_load`) where Vereda names its caller, and prints an assert's
condition or message after the line. These tests now expect only what both
tools report, the failing property and line, and drop the rest.

Each counterexample test was run through ESBMC too: in all 27 both tools
report a violation at the same line, so the tests where it is the same
property drop their trace values and pin that property and line.

The 45 tests rewritten so are in the importer's PRESERVED_TESTS, which a
rerun leaves alone. The others keep their expectations, as Vereda misses
the check or reports another property: argv's and envp's strings, which
Vereda makes long enough that byte 256 is in bounds (github_10239_fail,
github_10382_fail); ESBMC's incompatible base type and same-object checks
(github_10891_fail, github_1537); alignment, which Vereda checks only under
`--ub-alignment-check` while ESBMC does by default (the four github_7707
tests; with the flag two pass and two fold the check); github_7855, where
Vereda does not report `(void)copy.next->next` at line 28, which reads no
value (UBSan, like Vereda, stops at the member access through the null
container at line 35); github_8524_null_fail, where Vereda prints `(null)` for a NULL
`%s` as glibc does; github_8700_fail, where Vereda reports the overflow at
line 10 as `__builtin_unreachable`; and
multi_property_incremental_check_in_skipped_assert_fail, whose bounds
violation at i == 2 Vereda does not list.

In all, 106 imported tests go from FUTURE to CORE.

Follow-up issues: #352 (alignment on by default), #863 (argv's and envp's
string lengths), #864 (same-object comparisons), #865 (`_BitInt` overflow).
