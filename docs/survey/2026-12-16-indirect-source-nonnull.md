# Source nonnull contracts on indirect calls (#1597)

Clang 23.1.6 emits a recovering handler for a direct call and no handler
for the equivalent indirect call. The declaration of `use` in #1597 has
only `noundef` on the pointer with or without the sanitizer. The issue
example gives SUCCESSFUL and zero properties at `cca6b3aed`.

## Carry the contract to the target

For C pointer checking, request textual LLVM IR. When the input contains
an indirect call, obtain Clang's resolved attributes from the text AST.
Clang 23's JSON AST omits the parameter indices. The text dump includes
indices after macro expansion and on inherited attributes. A parameter
attribute names just that parameter. A bare function attribute means
every pointer parameter. With multiple inputs any translation unit can
supply the target, including a module with only direct calls.

The temporary module records a reference to the function, the source
arity and the indices in named metadata. Linking therefore keeps two
internal functions named `use` separate. At load time skip the hidden
structure return argument and exclude by-value aggregate pointers.
Skip a mapping when the arity still differs (#1952). Consume the records
before optimization and let the existing indirect-call lowering check
each selected target at the call location. Direct source calls keep
Clang's instrumentation. The zero-length memory exceptions follow the
same policy as the direct handlers.

## Checks

The bodyless target and the macro-declared definition each produce one
failed argument property on ILP32 and LP64. A conditional target can
accept null on its uncontracted arm. The linked test passes null to two
same-named local functions and reports only the contracted one. Disabled
and filtered checks still give SUCCESSFUL.

For an initial timing check I alternated old and new front ends with
their respective Release binaries, 14 runs each at unwind three while
other builds ran on separate CPUs. Median wall times in milliseconds
were 175.3 to 179.0 for `nonnull_location_false.c`, 149.6 to 151.9 for
`loop_nested.c`, and 143.8 to 163.3 for the issue example. Only the
last of these invokes the extra AST pass.

Follow-up issues: #1952 (ABI-split aggregates).
