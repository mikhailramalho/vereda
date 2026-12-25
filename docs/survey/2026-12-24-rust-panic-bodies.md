# Bodies of Rust's panic functions

A call to a Rust panic function is a failed assertion that ends the path. The
walker never enters the body. The body still stayed in the module with the
formatting code and tables it reaches, and each of those is an object that
gets an address and must be kept apart from every other.

The loader now removes these bodies before it prunes what the entry function
cannot reach. The names that count as a panic are the ones the walker already
used, moved to one function that both call.

## Soundness

A call to a function on the list never ran its body, so no path changes and
the failure is reported as before. Nothing else reads the body: a function
stays when anything outside a panic body refers to it. A pointer to a panic
function still names that function. Only names with Rust's mangling count, by
the test the walker uses, so C and C++ programs are not affected. A function an
alias names keeps its body, as LLVM needs a definition behind an alias.

## Gain

Of 27 harnesses sampled from the Rust standard library, 13 pass within 120 s
with the change and 12 without. The new one, `checked_f32_to_int_unchecked_i64`,
takes 3 s. Four that already passed go from about 20 s to 3 s, among them
`widening_mul_u32_large`, with 39 objects instead of 274.

Two harnesses that fail either way are slower. In two runs each,
`check_mul_u32_edge` took 62 s and 78 s before and 162 s and 206 s now, and
`verify_unit::check_default` 114 s and 120 s before and 140 s and 170 s now, so
both miss the 120 s limit. Their walks have the same checks and symbols and two
objects fewer; all the extra time is in the solver.

Follow-up issues: none
