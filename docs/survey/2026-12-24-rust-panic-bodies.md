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
the test the walker uses, so C and C++ programs are not affected.

## Gain

Of 27 harnesses sampled from the Rust standard library, 7 pass with the change
and 5 without. The two new ones, `check_align_of_val_raw_dangling_u64` and
`checked_f32_to_int_unchecked_i64`, ran for 120 s before and now take 3 s and
2 s. Two that already passed go from 17 s to 2 s: `widening_mul_u32_large` has
53 objects instead of 290 and `check_align_of_val_slice_i64` 54 objects instead of 289.

Follow-up issues: none
