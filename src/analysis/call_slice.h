// Stage analysis: backward call edges for slicing invariant candidates.
#pragma once
#include "ir/callee.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/SetVector.h>
#include <llvm/ADT/SmallVector.h>

namespace vereda::analysis {
// Each analysis chooses which calls to visit and which end a path.
struct CallSlice {
  using Fn = const llvm::Function *;
  llvm::DenseMap<Fn, llvm::SmallVector<const llvm::CallBase *>> sites;
  llvm::SetVector<Fn> relevant;

  void includeCallers() {
    for (size_t i = 0; i < relevant.size(); ++i)
      for (auto *site : sites[relevant[i]])
        relevant.insert(site->getFunction());
  }

  // A formal depends on each actual. A call result depends on the return
  // values, not unconditionally on every argument passed at the call site.
  void addInputs(const llvm::Value *v, llvm::SmallVectorImpl<const llvm::Value *> &todo) {
    if (auto *arg = llvm::dyn_cast<llvm::Argument>(v)) {
      for (auto *site : sites[arg->getParent()])
        if (auto *actual = ir::calledArgument(*site, *arg))
          todo.push_back(actual);
    } else if (auto *call = llvm::dyn_cast<llvm::CallBase>(v)) {
      if (auto *callee = ir::calledFunction(*call))
        for (auto &b : *callee)
          if (auto *ret = llvm::dyn_cast<llvm::ReturnInst>(b.getTerminator());
              ret && ret->getReturnValue())
            todo.push_back(ret->getReturnValue());
    }
  }
};
} // namespace vereda::analysis
