# Loader-side source nonnull contracts (#1597)

Snapshot defined functions' pointer contracts immediately after parsing the input
module, before any loader transformation, using the existing `vereda.nonnull`
parameter mark. `readModule` only parses IR. The C front end uses
`-Xclang -disable-llvm-passes`, so FunctionAttrs and other LLVM inference passes
cannot have added attributes before this snapshot. Later inferred attributes do
not become source contracts.

Clang retains definition contracts, including inherited function attributes,
indexed parameters and parameter attributes. LLVM's `hasNonNullAttr` also accepts
nonzero dereferenceability in address space zero. The static-array probe emits
`dereferenceable(4)`: C17 6.7.6.3p7 requires an argument to provide access to the
first element of an array of at least the specified size, so null violates that
contract. Hidden structure-return and by-value ABI pointers are excluded.

The existing indirect-call lowering checks each selected target's mark in its
own dispatch branch, before constructing the direct call. It also handles calls
made direct by mem2reg. Direct source calls keep Clang's sanitizer handlers;
declaration-only library targets keep the loader's existing contract table.
No extra Clang invocation, AST contract dump, named metadata writer, plugin or
forced textual IR is needed. Linked local functions retain their own attributes.
Witness declaration AST commands now discard compilation-mode flags so they
work independently of bitcode versus textual output.

The original bodyless `use` tests had no library contract-table entry. They now
provide definitions, including the aggregate-return case, preserving their
expected violations without relying on undefined external functions. The other
PR tests and their safe and disabled twins remain intact.

The build and all 67 nonnull/pointer-check tests pass. The four failing PR
examples are SUCCESSFUL on main and FAILED with this change; safe and disabled
twins remain SUCCESSFUL. Native ASan/UBSan builds run, but these sanitizers do not
instrument indirect nonnull contracts, so their zero exits cannot independently
validate the expected undefined behavior. Full-suite results are recorded in the
review report.

Follow-up issues: #1952
