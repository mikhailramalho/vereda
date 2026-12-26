// The domain owns its joins. Check the scheduling and edge contracts directly.
#undef NDEBUG
#include "analysis/forward_fixpoint.h"
#include <cassert>
#include <deque>
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/SourceMgr.h>

using namespace llvm;
using Flow = vereda::analysis::ForwardFixpoint<unsigned>;

int main() {
  LLVMContext context;
  SMDiagnostic error;
  auto module = parseAssemblyString(R"(
    define void @f(i1 %c) {
    entry:
      br i1 %c, label %join, label %join
    dead:
      br label %join
    join:
      br label %loop
    loop:
      br i1 %c, label %loop, label %exit
    exit:
      ret void
    }
  )", error, context);
  assert(module);
  auto &f = *module->getFunction("f");
  auto *entry = &f.getEntryBlock();
  auto *join = entry->getTerminator()->getSuccessor(0);
  auto *loop = join->getTerminator()->getSuccessor(0);
  Flow flow, projected;
  flow.prepare(f, false);
  projected.prepare(f, true);
  assert(flow.order.size() == 4 && flow.headers.size() == 1 && flow.headers.contains(loop));
  assert(projected.headers.contains(join) && projected.headers.contains(loop));

  DenseMap<const BasicBlock *, unsigned> out{{entry, 7}};
  unsigned received = 0;
  auto assume = [](unsigned &, const Value *, bool) { return false; };
  auto receive = [&](const BasicBlock *p, unsigned state) {
    assert(p == entry && state == 7);
    ++received;
  };
  // No arm can be inferred when the two destinations coincide.
  flow.incoming<true>(join, out, assume, receive);
  assert(received == 1);
  flow.incoming<false>(join, out, assume, receive);
  assert(received == 3);

  unsigned up = 0, down = 0;
  flow.solve(true, 2, [&](const BasicBlock *b, unsigned, bool ascending, bool &changed) {
    if (b == loop) {
      if (ascending)
        changed = ++up < 3;
      else
        ++down;
    }
  });
  assert(up == 3 && down == 2);

  // A self edge can requeue the active point. Both contributions
  // must arrive before that point runs again, with just one visit.
  struct Bits {
    unsigned mask = 0;
    bool join(Bits other) {
      auto old = mask;
      mask |= other.mask;
      return old != mask;
    }
  };
  DenseMap<BasicBlock *, Bits> states;
  unsigned visits = 0;
  auto step = [&](BasicBlock *block, Bits state, auto propagate) {
    assert(block == loop);
    ++visits;
    if (!state.mask) {
      propagate(loop, Bits{1});
      propagate(loop, Bits{2});
    } else
      assert(state.mask == 3);
    return true;
  };
  assert(vereda::analysis::ForwardFixpoint<Bits>::solveRegion(loop, states, step));
  assert(visits == 2);

  // A failed meet aborts the proof even when more work is pending.
  visits = 0;
  assert(!Flow::solveWorklist(loop, [&](BasicBlock *block, auto enqueue) {
    ++visits;
    enqueue(block);
    return visits == 1;
  }));
  assert(visits == 2);

  // During closure a new context appears. It needs its own visit and
  // another complete check of every context, including the original.
  Flow::Worklist work;
  work.append(f);
  std::deque<unsigned> points{0};
  bool grew = false;
  bool closed = work.solve(points, grew, [&](unsigned &visits) {
    ++visits;
    if (points.size() == 1) {
      grew = true;
      points.push_back(0);
      work.enqueue(loop, 1, points.back());
      work.enqueue(loop, 1, points.back());
    }
    return true;
  });
  assert(closed && points[0] == 2 && points[1] == 2);
}
