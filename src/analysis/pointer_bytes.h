// Stage analysis: finds heap addresses a program reads as integers.
#pragma once

namespace llvm {
class Function;
} // namespace llvm

namespace vereda::analysis {
class ModuleAnalyses;

// Whether the program may see the address of a heap block without a
// conversion to an integer: it reads bytes that may hold a pointer to one (a
// union, memcmp, a loop over the bytes), and what it reads meets another
// value in a comparison or goes where nothing follows it. Bytes only copied,
// or compared with constants, tell nothing. A may-analysis: bytes it cannot
// place count as any pointer's.
bool observesPointerBytes(const llvm::Function &entry, ModuleAnalyses &analyses);

} // namespace vereda::analysis
