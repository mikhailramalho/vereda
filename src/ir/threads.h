// Stage ir: module queries and proof rewrites for threads and synchronization.
#pragma once

namespace llvm { class Function; class Module; }

namespace vereda::ir {
bool needsMutexLedger(const llvm::Module &module);
// Includes sequential barriers that can block without a ledger.
bool usesSynchronization(const llvm::Module &module);
// Replace mutex calls only after proving every reachable call completes and
// its return value is fixed by a global NORMAL-mutex ownership invariant.
bool eraseTotalSynchronization(llvm::Function &function);
// A linked model whose transitive body has no hidden mutable state, so its
// accesses stay ordinary under threads.
bool argumentMemoryModel(const llvm::Function &root);
} // namespace vereda::ir
