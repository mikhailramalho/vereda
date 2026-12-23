// Stage analysis: proof-only sequential over-approximation of threaded executions.
#pragma once
namespace llvm { class Function; }
namespace vereda::analysis {
// Read-only rejection before cloning the proof module.
bool maySequentializeThreads(llvm::Function &entry, bool memorySafety);
// Mutates a disposable proof copy only. Refusal leaves that copy unusable.
bool sequentializeThreads(llvm::Function &entry, bool memorySafety);
}
