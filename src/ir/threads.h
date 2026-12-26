// Stage ir: module queries and proof rewrites for threads and synchronization.
#pragma once

namespace llvm { class Function; class Module; }

namespace vereda::ir {
bool needsMutexLedger(const llvm::Module &module);
// Includes sequential barriers that can block without a ledger.
bool usesSynchronization(const llvm::Module &module);
// Replace synchronization calls only after proving storage, lifetime,
// completion and the observed result on every reachable path.
bool eraseTotalSynchronization(llvm::Function &function, bool conditionsOnly = false);
// A linked model whose transitive body has no hidden mutable state, so its
// accesses stay ordinary under threads.
bool argumentMemoryModel(const llvm::Function &root);
} // namespace vereda::ir
