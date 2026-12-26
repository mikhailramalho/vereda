// Stage analysis: inductive unreach-call and race proofs over interleaved thread steps.
#pragma once

namespace llvm {
class Function;
}

namespace vereda::analysis {
class ModuleAnalyses;
// Independent TRUE-only SC proof; refusal leaves the bounded search enabled.
bool protocolRaceInvariant(llvm::Function &entry, ModuleAnalyses &analyses);
bool threadInvariant(llvm::Function &entry, ModuleAnalyses &analyses);
}
