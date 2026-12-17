// Stage analysis: excludes calls to the unreach-call targets by forward
// reachability with invariant loads and constant propagation for one scalar.
#pragma once

namespace llvm { class Function; }

namespace vereda::analysis {

enum class ErrorExclusion { None, ControlFlow, Invariant };
ErrorExclusion excludesErrorCalls(llvm::Function &entry, bool pragmaBounds);

} // namespace vereda::analysis
