// Stage analysis: sufficient conditions for race freedom in prepared threaded IR.
#pragma once

namespace llvm {
class Function;
class Value;
template <class PtrType> class SmallPtrSetImpl;
}

namespace vereda::analysis {
class ModuleAnalyses;
// Add the whole connected pointer flow only if all sources carry integers
// or null and no use observes the pointer as an address. Reuse proved only
// with the same entry and unchanged IR.
bool collectNumericPointers(const llvm::Function &entry, const llvm::Value *root,
                            llvm::SmallPtrSetImpl<const llvm::Value *> &proved);

bool provesRaceFreedom(llvm::Function &entry, ModuleAnalyses *shared = nullptr);
} // namespace vereda::analysis
