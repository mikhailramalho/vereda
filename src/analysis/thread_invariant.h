// Stage analysis: prove unreach-call by induction over interleaved thread steps.
#pragma once

namespace llvm {
class Function;
}

namespace vereda::analysis {
bool threadInvariant(llvm::Function &entry);
}
