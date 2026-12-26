// Stage analysis: scheduling and transfer primitives for forward data flow.
#pragma once
#include "analysis/numerical.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Instructions.h>
#include <deque>
#include <optional>
#include <set>
#include <tuple>

namespace vereda::analysis {

// Threshold sources and signedness belong to the domain. In particular,
// a threshold in one inlined body need not widen another copy's state.
template <class Marks> void addThreshold(Marks &marks, const llvm::APInt &value) {
  marks.push_back(value - 1);
  marks.push_back(value);
  marks.push_back(value + 1);
}

template <class Marks> void sortThresholds(Marks &marks, bool signedOrder) {
  llvm::sort(marks, [&](const llvm::APInt &a, const llvm::APInt &b) {
    return signedOrder ? a.slt(b) : a.ult(b);
  });
  marks.erase(std::unique(marks.begin(), marks.end()), marks.end());
}

// A path fact can follow a load into storage only while that value still
// represents the cell. The caller supplies the live indices.
template <class Cells>
void narrowCell(Cells &cells, unsigned index, const llvm::ConstantRange &range) {
  cells.set(index, cells.get(index).intersectWith(range));
}

template <class Get, class Narrow>
bool refineComparison(const llvm::ICmpInst &cmp, bool taken, Get get, Narrow narrow) {
  auto *a = cmp.getOperand(0), *b = cmp.getOperand(1);
  auto refined = numerical::refineICmp(taken ? cmp.getPredicate() : cmp.getInversePredicate(),
                                       get(a), get(b));
  if (!refined.feasible)
    return false;
  narrow(a, refined.lhs);
  narrow(b, refined.rhs);
  return true;
}

template <class Domain> class ForwardFixpoint {
  using Block = const llvm::BasicBlock *;

public:
  llvm::SmallVector<Block> order;
  llvm::DenseSet<Block> headers;

  // Retreating edges include self loops and cut every cycle. Some domains
  // also project at blocks with an unreachable predecessor.
  void prepare(const llvm::Function &f, bool includeUnreachable) {
    llvm::DenseMap<Block, unsigned> position;
    for (Block b : llvm::ReversePostOrderTraversal<const llvm::Function *>(&f)) {
      position[b] = order.size();
      order.push_back(b);
    }
    for (Block b : order)
      for (Block p : llvm::predecessors(b)) {
        auto it = position.find(p);
        if (it == position.end() ? includeUnreachable : it->second >= position.lookup(b)) {
          headers.insert(b);
          break;
        }
      }
  }

  // Copy predecessor state before narrowing. Parallel edges into the same
  // destination imply neither branch condition. PHIs are projected only
  // after the guard, using the predecessor's bindings.
  template <bool Unique, class Assume, class Receive>
  static void incoming(Block b, const llvm::DenseMap<Block, Domain> &out,
                       Assume assume, Receive receive) {
    llvm::SmallPtrSet<Block, 4> seen;
    for (Block p : llvm::predecessors(b)) {
      if constexpr (Unique)
        if (!seen.insert(p).second)
          continue;
      auto it = out.find(p);
      if (it == out.end())
        continue;
      Domain edge = it->second;
      if (auto *br = llvm::dyn_cast<llvm::CondBrInst>(p->getTerminator());
          br && br->getSuccessor(0) != br->getSuccessor(1) &&
          !assume(edge, br->getCondition(), br->getSuccessor(0) == b))
        continue;
      receive(p, std::move(edge));
    }
  }

  // A transfer reports changes at its own stabilization points. The
  // changed prefix also lets sparse clients skip a stable RPO prefix.
  template <class Transfer>
  void solve(bool ascendAcyclic, unsigned descents, Transfer transfer) const {
    auto sweep = [&](bool ascending) {
      bool changed = false;
      for (unsigned n = 0; n < order.size(); ++n)
        transfer(order[n], n, ascending, changed);
      return changed;
    };
    if (ascendAcyclic || !headers.empty())
      while (sweep(true))
        ;
    for (unsigned n = 0; n < descents; ++n)
      sweep(false);
  }

  // The first caller or return initializes its summary without widening.
  // Subsequent growth and the decision to notify callers depend on the
  // domain's join; it may update a persistent state in place.
  template <class Join>
  static bool updateSummary(std::optional<Domain> &old, Domain incoming, Join join) {
    if (old)
      return join(*old, incoming);
    old.emplace(std::move(incoming));
    return true;
  }

  // A domain with a fallible meet or a distinct unseen state owns its
  // updates and enqueues changed destinations. Permit a self edge to
  // enqueue the current block while coalescing duplicate pending work.
  template <class Node, class Visit>
  static bool solveWorklist(Node entry, Visit visit) {
    std::deque<Node> pending{entry};
    llvm::SmallPtrSet<Node, 16> queued{entry};
    auto enqueue = [&](Node dest) {
      if (queued.insert(dest).second)
        pending.push_back(dest);
    };
    while (!pending.empty()) {
      Node block = pending.front();
      pending.pop_front();
      queued.erase(block);
      if (!visit(block, enqueue))
        return false;
    }
    return true;
  }

  // A finite-height region with a bottom state can propagate strict joins
  // directly. Snapshot the input before joining any back edge.
  template <class Node, class Transfer>
  static bool solveRegion(Node entry, llvm::DenseMap<Node, Domain> &states, Transfer transfer) {
    return solveWorklist(entry, [&](Node block, auto enqueue) {
      auto propagate = [&](Node dest, const Domain &edge) {
        if (states[dest].join(edge))
          enqueue(dest);
      };
      return transfer(block, Domain(states[block]), propagate);
    });
  }

  // Context-sensitive analysis discovers points during transfer. Schedule
  // them in caller and block RPO with insertion order breaking ties. Drain
  // the queue before checking closure over *every* reached point. A growing
  // return summary can discover more contexts during the closure check.
  class Worklist {
    llvm::DenseMap<Block, unsigned> position;
    std::set<std::tuple<unsigned, unsigned, Domain *>> pending;

  public:
    void append(const llvm::Function &f) {
      for (Block b : llvm::ReversePostOrderTraversal<const llvm::Function *>(&f))
        position[b] = position.size();
    }
    void clear() { pending.clear(); }
    void enqueue(Block b, unsigned sequence, Domain &point) {
      pending.emplace(position.lookup(b), sequence, &point);
    }

    template <class Points, class Visit>
    bool solve(Points &points, bool &grew, Visit visit) {
      do {
        while (!pending.empty()) {
          auto *point = std::get<2>(*pending.begin());
          pending.erase(pending.begin());
          if (!visit(*point))
            return false;
        }
        grew = false;
        for (unsigned n = 0, size = points.size(); n < size; ++n)
          if (!visit(points[n]))
            return false;
      } while (grew);
      return true;
    }
  };
};
} // namespace vereda::analysis
