// Stage analysis: share loop and dominance information within a read-only pass.
#pragma once
#include <memory>
#include <llvm/ADT/DenseMap.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/Dominators.h>

namespace llvm { class ScalarEvolution; }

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

// One owner per read-only module. Function identities also distinguish
// different entry roots. Drop all references before changing or freeing IR.
class PointsTo;
class ModuleAnalyses : public LoopCache {
  struct Data;
  std::unique_ptr<Data> data;

public:
  ModuleAnalyses();
  ~ModuleAnalyses();
  const PointsTo &pointsTo(const llvm::Function &entry, bool uninitialisedUnknown = true);
  bool observesPointerBytes(const llvm::Function &entry);
  // Candidate generation uses the target defaults. The walk also honors
  // function-specific library attributes, which can change SCEV results.
  llvm::ScalarEvolution &scev(llvm::Function &f, bool functionAttributes);
};
} // namespace vereda::analysis
