# Standard output in the threaded walk

For #2150, check every use of the stdout or stderr slot and its loaded
pointer before modelling output. A worker walked later can redirect a
stream. The nonnull sanitizer also uses the loaded pointer in a comparison,
which leaves the stream intact.

For fwrite, use the object size times the element count
when both are concrete and the product fits the existing string read limit.
Zero length reads no bytes and returns zero. Otherwise a short write can
return any number of complete elements up to the requested count.
Each shared byte gets a sequentially consistent
read event at the call, including the last byte of the last element. Private
bytes use the ordinary access checks. Constant printf and fprintf formats
with scalar arguments read through the terminating zero. The character in
fputc has already been evaluated.

A null worker argument exposed a debug assertion while finding shared
locals. LLVM 23 gives constant data no use list. Skip these values before
walking users, since they cannot identify a stack allocation.

The six output tests and 26 data race tests passed. Rerunning all 18
task and property pairs from #2150 with ILP32 and k-induction moved every
first thread refusal from fwrite to __isoc99_sscanf. All 18 still gave
UNKNOWN.

Follow-up issues: #2156
