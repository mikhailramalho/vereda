# Retain ordinary byte transfers during leak checking

In #2501 the i386 declarations use unsigned long for the length. Clang
emits a call on this target because size_t is unsigned int. InstCombine
can recognize the library function again from its LLVM type and turn
the transfer into an integer store. The pointer bits survive but their
provenance is lost. Mark plain calls to the memcpy and memmove declarations
nobuiltin when preserving transfer intrinsics for memory tracking. The
walker then handles them as byte copies.

Compared with ccaf8b637 on LLVM 23.1.6, the issue reproducer changed from
FALSE_MEMTRACK to TRUE at 32 bits and remained TRUE at 64 bits. The i386
prepared IR kept the call in place of the i32 store. Flipping the first
copied byte gave FALSE_MEMTRACK at both widths. The new regression keeps
two independent pointers through memcpy and memmove. The focused suite
had 561 passes and 46 skips including two direct tests built and rerun
separately.

Follow-up issues: none
