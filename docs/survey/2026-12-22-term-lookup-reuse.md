# Reuse term lookup results

Compared with 98d570955 using LLVM 23.1.6 in Release mode. The probe has
500 groups of two fresh nondeterministic i32 values. Their sum masked
with 4095 indexes a 4096-element global i32 array with a symbolic value
in slot zero. A running sum of the reads feeds the final assertion.

Temporary counters at each memo lookup including the inline search in
make counted 4,002 Add and 1,000 Select lookups before and 2,002 and
500 after. These count searches, excluding insertion and collision steps.
SMT commands matched byte for byte. The uninstrumented dump wall medians
across 16 alternating pairs were flat at 91.4 and 90.9 ms. This shows a
reduction in repeated work without a measurable end-to-end speedup.
The YAML violation witness for witness_summary_reused_site_false matched
apart from the generated UUID.

The two operand orders still have their original lookup priority. The
fallback checks the entry count before reusing a miss from before linear
normalization. A Select that hits an existing node leaves the count
unchanged, keeping the original preservation-equation trigger for havoc.

Follow-up issues: none
