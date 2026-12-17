// Stage analysis: sufficient conditions for race freedom in prepared threaded IR.
#pragma once

namespace llvm {
class Function;
}

namespace vereda::analysis {
bool provesRaceFreedom(llvm::Function &entry);
} // namespace vereda::analysis
