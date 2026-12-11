# Linking the Rust standard library's bodies

Recorded 2026-12-10, rustc 1.100.0 (LLVM 23.1.5), for #1091 and #334.

## What went wrong

`fn main() { let mut v = Vec::new(); v.push(1u8); assert!(v[0] == 1); }`
gave VERIFICATION FAILED with a NULL dereference in `Vec::push_mut` (#1091).
The program's IR only declares `RawVec<u8>::grow_one`: its body is in the
precompiled alloc crate. The walker skipped the bodyless call, so the vector
kept capacity 0 and the dangling pointer of `Vec::new` (address 1), and the
write through it failed. The allocator shims were not involved.
`String::from` and `vec![0; n]` failed the same way through
`RawVecInner::try_allocate_in`, and `Vec<i32>::push` gave UNKNOWN through
`RawVecInner::grow_amortized`, which returns a struct (#334).

## Not adopted

`-Zshare-generics=no` does not help: `grow_one` is `#[inline(never)]`, and
rustc always takes such a function's upstream instance. `-C lto=fat` with
`--emit=llvm-bc` writes the module before LTO. Modelling the RawVec internals
by hand would follow every rustc release.

## Adopted

The sysroot's rlibs carry each crate's bitcode in the `.llvmbc` section of
their objects. `vereda.py` unpacks them with `llvm-ar`, takes the section out
with `llvm-objcopy`, merges the crates with `llvm-link` into
`rust-std-<hash>.bc` beside the binary (the hash is of the rustc path and
`rustc -vV`), and links each Rust program with `llvm-link --only-needed`
against it. A missing tool, or rlibs without bitcode, gives a one-line
warning and today's behaviour.

core and alloc alone fix only `Vec<u8>::push`. A shared generic instance
lives in whichever crate first needed it: `RawVecInner::grow_amortized`,
`try_allocate_in` and the `Vec<u8>` drop are gimli's. So every crate is
taken except five. std's bodies pull in the whole runtime through
`lang_start_internal`, which the walker never runs: the linked module grew to
3 MB, loading took 0.5 s, and the `String::from` probe then did not finish in
120 s; the walker already knows std's exits and panics by name.
compiler_builtins defines `sqrt`, `floor` and the like, which ir turns into
intrinsics when they have no body. panic_unwind defines the symbols of
panic_abort. test and proc_macro are no part of a program.

The library is a release build: its own arithmetic is unchecked and its
debug assertions are compiled out. Generic code instantiated in the program
keeps the program's overflow checks.

## Three things the optimised bodies needed

`llvm.experimental.noalias.scope.decl` is now a no-op in the walker; it only
names a scope for `!noalias` metadata.

`mustprogress`. The loader refuses a module that carries it, because clang
states it for C++ functions and (as loop metadata) for C loops, and
LoopDeletion may already have removed a loop on its strength. The library
bitcode of core, alloc, std and their dependencies carries the function attribute
on 81 attribute groups, every one
together with `willreturn`, and has no `llvm.loop.mustprogress`. rustc never
states it, since a Rust loop may run forever; LLVM adds it in
`inferAttributesFromOthers` (Local.cpp) to any function that is `willreturn`.
Without a stated `mustprogress`, FunctionAttrs gives `willreturn` only to a
body with no back edge whose calls all return (`functionWillReturn`), so no
loop was deleted because of the attribute, and it says nothing a walk of the
body would not find. The rule chosen: `mustprogress` is tolerated on a
function that is also `willreturn` and is either a declaration or carries a
Rust v0 symbol name (a `.N` suffix that linking adds is ignored). A
declaration has no body to have lost a loop, and LoopDeletion looks at the
attribute of the function that holds the loop, never at a callee's; the
library declares `strlen` and `memcmp` this way. A C or C++ definition with
both attributes is still refused, because there `willreturn` may itself come
from a stated `mustprogress` ("a must-progress function without side effects
must return"). The attribute is stripped after the check, as before, so
LoopInfo, SCEV and the termination analysis never see it. This holds for
every property, termination included: the bodies still contain every loop
rustc emitted, unless LLVM proved it finite. The one change for C is that a
module whose only `mustprogress` sits on `willreturn` declarations now loads.

Panic classification. `core::slice::index::slice_index_fail` now has a body,
and the walker reported the panic inside it as "Rust panic" instead of "array
bounds violated". A library function whose name marks an overflow or bounds
failure keeps that classification with a body; other library functions with
a body are walked.

## Results

The #1091 program is SUCCESSFUL; with `v[0] == 2` it fails with a Rust
panic, and indexing `v[2]` after two pushes fails with array bounds violated.
`Vec<i32>::push` and the `String::from` plus `vec![0u8; 3]` probe of #334 are
SUCCESSFUL, the latter's wrong-length twin FAILED. The existing Rust tests
keep their verdicts.

Cost on `rust_heap_safe.rs`, loaded machine, three runs each: front end wall
time 0.64 s to 0.71 s, the binary's total 0.077 s to 0.096 s, its peak
memory 49 MB to 58 MB. The linked module of a small program is 60 to 70 KB.
The cached library module is 3.2 MB and takes about 1 s to build, once per
compiler and build directory.

## Remaining gaps

A loop of three `push` calls followed by `iter().sum()` does not finish in
120 s. `Vec<i32>::push` twice takes 2.2 s and 187 MB. Functions instantiated
only in std stay bodyless. A write through the dangling address 1 is worded
as a NULL pointer dereference. The cache needs a writable binary directory;
elsewhere the front end extracts on every run, or falls back.
