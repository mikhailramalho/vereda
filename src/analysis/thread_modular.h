// Stage analysis: proof-only sequential over-approximation of threaded executions.
#pragma once
namespace llvm { class Function; }
namespace vereda::analysis {
// Mutates a disposable proof copy only. Refusal leaves that copy unusable.
bool sequentializeThreads(llvm::Function &entry, bool memorySafety);
}
