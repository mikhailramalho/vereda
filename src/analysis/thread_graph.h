// Stage analysis: static synchronization edges of the reachable call graph.
#pragma once
#include "ir/sync.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>

namespace vereda::analysis {

// Discover edges lazily as each proof visits calls. A site can execute in
// several thread contexts. Keep the IR operands, never a dynamic thread ID,
// a points-to guess or a conclusion about ownership. A join's handle is
// an SSA value and needs the consuming proof's own provenance check.
class ThreadGraph {
public:
  struct Edge {
    ir::SyncOp op;
    llvm::Value *handle = nullptr;
    llvm::Value *start = nullptr;
    llvm::Value *argument = nullptr;
    llvm::Value *attributes = nullptr;
    llvm::Value *result = nullptr;
    llvm::Value *mutex = nullptr;
    llvm::Value *condition = nullptr;

    bool defaultSpawn() const {
      return attributes && llvm::isa<llvm::ConstantPointerNull>(attributes);
    }
    bool ignoresResult() const {
      return result && llvm::isa<llvm::ConstantPointerNull>(result);
    }
    llvm::Function *worker() const {
      return start ? llvm::dyn_cast<llvm::Function>(start->stripPointerCasts()) : nullptr;
    }
  };

  // Decode once per static call. Leave absent or malformed operands null.
  // By value so recursion may grow the graph while a caller holds an edge.
  Edge edge(const llvm::CallBase &call, llvm::StringRef name) {
    if (auto it = edges.find(&call); it != edges.end())
      return it->second;
    using ir::SyncOp;
    Edge e{ir::syncOp(name)};
    if (e.op == SyncOp::None)
      return e;
    if (e.op == SyncOp::Create && call.arg_size() == 4) {
      e.handle = call.getArgOperand(0);
      e.attributes = call.getArgOperand(1);
      e.start = call.getArgOperand(2);
      e.argument = call.getArgOperand(3);
    } else if (e.op == SyncOp::Join && call.arg_size() == 2) {
      e.handle = call.getArgOperand(0);
      e.result = call.getArgOperand(1);
    } else if (ir::mutexOp(e.op) || e.op == SyncOp::ModelMutexInit) {
      if (!call.arg_empty()) e.mutex = call.getArgOperand(0);
    } else if (ir::condLifecycle(e.op) || ir::condWait(e.op)) {
      if (!call.arg_empty()) e.condition = call.getArgOperand(0);
      if (ir::condWait(e.op) && call.arg_size() >= 2) e.mutex = call.getArgOperand(1);
    }
    edges.try_emplace(&call, e);
    return e;
  }

private:
  llvm::DenseMap<const llvm::CallBase *, Edge> edges;
};

} // namespace vereda::analysis
