#include "analysis/loop_cache.h"
#include "analysis/andersen.h"
#include "analysis/pointer_bytes.h"

#include <llvm/Analysis/AssumptionCache.h>
#include <llvm/Analysis/ScalarEvolution.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/IR/Module.h>

using namespace llvm;

namespace vereda::analysis {
struct ModuleAnalyses::Data {
  struct Evolution {
    TargetLibraryInfo library;
    AssumptionCache assumptions;
    ScalarEvolution se;

    Evolution(Function &f, DominatorTree &dt, LoopInfo &loops, TargetLibraryInfo tli)
        : library(std::move(tli)), assumptions(f),
          se(f, library, assumptions, dt, loops) {}
  };
  DenseMap<std::pair<const Function *, unsigned>, std::unique_ptr<PointsTo>> graphs;
  DenseMap<const Function *, bool> observations;
  struct PerFunction {
    std::unique_ptr<Evolution> defaults, withAttributes;
    Evolution *queries[2] = {};
  };
  DenseMap<const Module *, std::unique_ptr<TargetLibraryInfoImpl>> libraries;
  DenseMap<Function *, PerFunction> evolutions;
};

ModuleAnalyses::ModuleAnalyses() : data(std::make_unique<Data>()) {}
ModuleAnalyses::~ModuleAnalyses() = default;

const PointsTo &ModuleAnalyses::pointsTo(const Function &entry, bool uninitialisedUnknown) {
  auto &graph = data->graphs[{&entry, uninitialisedUnknown}];
  if (!graph)
    graph = std::make_unique<PointsTo>(entry, uninitialisedUnknown);
  return *graph;
}

bool ModuleAnalyses::observesPointerBytes(const Function &entry) {
  auto [it, fresh] = data->observations.try_emplace(&entry);
  if (fresh) {
    // Only this query needs the graph with uninitialised values ignored.
    // Retain its result, but release a graph created just for the search.
    std::pair<const Function *, unsigned> key{&entry, false};
    bool borrowed = data->graphs.contains(key);
    it->second = analysis::observesPointerBytes(entry, *this);
    if (!borrowed)
      data->graphs.erase(key);
  }
  return it->second;
}

ScalarEvolution &ModuleAnalyses::scev(Function &f, bool functionAttributes) {
  auto &info = data->evolutions[&f];
  auto *&cached = info.queries[functionAttributes];
  if (!cached) {
    auto &impl = data->libraries[f.getParent()];
    if (!impl)
      impl = std::make_unique<TargetLibraryInfoImpl>(f.getParent()->getTargetTriple());
    TargetLibraryInfo defaults(*impl);
    TargetLibraryInfo tli = functionAttributes ? TargetLibraryInfo(*impl, &f) : defaults;
    // Reuse only with exactly matching library availability. A one-way
    // compatibility test would allow stronger assumptions in the walk.
    auto &slot = tli.areInlineCompatible(defaults, /*AllowCallerSuperset=*/false)
                     ? info.defaults : info.withAttributes;
    if (!slot) {
      auto &[dt, loops] = get(f);
      slot = std::make_unique<Data::Evolution>(f, dt, loops, std::move(tli));
    }
    cached = slot.get();
  }
  return cached->se;
}
} // namespace vereda::analysis
