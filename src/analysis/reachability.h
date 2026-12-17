// Stage analysis: excludes calls to the unreach-call targets by forward
// reachability with invariant scalar loads.
#pragma once

namespace llvm { class Function; }

namespace vereda::analysis {

bool excludesErrorCalls(llvm::Function &entry, bool pragmaBounds);

} // namespace vereda::analysis
