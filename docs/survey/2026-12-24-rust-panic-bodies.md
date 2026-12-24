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
function still names that function. Only names with Rust's mangling count, so C
programs are not affected.

Follow-up issues: none
