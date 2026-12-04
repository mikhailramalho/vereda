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
