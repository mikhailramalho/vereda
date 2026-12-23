// Stage analysis: share loop and dominance information within a read-only pass.
#pragma once
#include <memory>
#include <llvm/ADT/DenseMap.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/Dominators.h>

namespace vereda::analysis {
// Destroy the cache before editing the CFG. Recursive call-graph traversals
// can add another function while holding references to the current loops.
class LoopCache {
  struct Info {
    llvm::DominatorTree dt;
    llvm::LoopInfo loops;
    explicit Info(llvm::Function &f) : dt(f), loops(dt) {}
  };
  llvm::DenseMap<llvm::Function *, std::unique_ptr<Info>> functions;

public:
  Info &get(llvm::Function &f) {
    auto &info = functions[&f];
    if (!info)
      info = std::make_unique<Info>(f);
    return *info;
  }
};
} // namespace vereda::analysis
