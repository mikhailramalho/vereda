# Threaded aggregate accesses

For #2153, split whole struct and array loads and stores into field
instructions before preserving shared accesses as volatile. Each leaf
then uses the normal scalar event encoding, including pointer provenance
and race checks. LLVM computes offsets through the target layout. The
split stops with UNKNOWN above 65,536 visited nodes or depth 256.

The cafe_ccic inputs define their own memcpy. A compiler-generated
transfer must still copy bytes, so use a separate clone of the byte model
when a program definition occupies the ordinary name. Lower transfer
intrinsics both before scalar optimization and before model linking.
InstCombine introduced additional copies of constant strings.

The walker already allocates fixed arrays and structs per execution.
The allocation rejected in hmcslock was a variable-length array of
pointers. Private dynamic storage now uses the existing checked size and
per-thread allocation path. Published dynamic stack sites remain excluded.

All 114 thread_, pthread_ and data_race regression runs passed, including
four new tests. The 14 ILP32 task and property pairs in #2153 were run
with k-induction in a Clang 23 build at -O0 with assertions disabled.
Ten driver cases reached the unsupported locked bit reset in clear_bit.
All four hmcslock cases reached the 35-second limit. Neither original
refusal appeared.

Follow-up issues: #2157
