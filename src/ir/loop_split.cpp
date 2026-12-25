#include "ir/loop_split.h"
#include <llvm/ADT/MapVector.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/Transforms/Utils/Cloning.h>
#include <llvm/Transforms/Utils/Local.h>
#include <llvm/Transforms/Utils/PromoteMemToReg.h>
#include <llvm/Transforms/Utils/SSAUpdater.h>
#include <map>
#include <tuple>

using namespace llvm;

namespace vereda::ir {

// Marks a branch, and so its copies, that a split already used.
static constexpr StringLiteral used = "vereda.split";

// The way each successor of the branch counts as. Those outside the loop get none.
static MapVector<BasicBlock *, unsigned> waysOf(Instruction &branch, const Loop &loop) {
  MapVector<BasicBlock *, unsigned> ways;
  for (BasicBlock *next : successors(&branch))
    if (loop.contains(next) && next != loop.getHeader())
      ways.try_emplace(next, ways.size() + 1);
  return ways;
}

BranchHistories::BranchHistories(const Loop &loop) {
  BasicBlock *header = loop.getHeader(), *entry = loop.getLoopPreheader();
  BasicBlock *latch = loop.getLoopLatch();
  if (!entry || !latch)
    return;
  SmallPtrSet<const BasicBlock *, 16> inner;
  for (const Loop *sub : loop)
    inner.insert_range(sub->blocks());
  auto *ty = Type::getInt32Ty(header->getContext());
  auto *none = ConstantInt::get(ty, 0);
  for (BasicBlock *bb : loop.blocks()) {
    Instruction *branch = bb->getTerminator();
    if (inner.contains(bb) || !isa<CondBrInst, SwitchInst>(branch) || branch->hasMetadata(used))
      continue;
    auto ways = waysOf(*branch, loop);
    if (ways.size() < 2)
      continue;
    auto way = [&](BasicBlock *next) { return ConstantInt::get(ty, ways.lookup(next)); };
    IRBuilder<ConstantFolder, IRBuilderCallbackInserter> b(
        header->getContext(), ConstantFolder(),
        IRBuilderCallbackInserter([&](Instruction *i) { added.push_back(i); }));
    b.SetInsertPoint(branch);
    Value *taken;
    if (auto *br = dyn_cast<CondBrInst>(branch)) {
      taken = b.CreateSelect(br->getCondition(), way(br->getSuccessor(0)),
                             way(br->getSuccessor(1)));
    } else {
      auto *sw = cast<SwitchInst>(branch);
      taken = way(sw->getDefaultDest());
      for (auto &c : sw->cases())
        taken = b.CreateSelect(b.CreateICmpEQ(sw->getCondition(), c.getCaseValue()),
                               way(c.getCaseSuccessor()), taken);
    }
    SmallVector<PHINode *, 8> joins;
    SSAUpdater ssa(&joins);
    ssa.Initialize(ty, "way");
    ssa.AddAvailableValue(header, none);
    ssa.AddAvailableValue(bb, taken);
    Value *now = ssa.GetValueAtEndOfBlock(latch);
    added.insert(added.end(), joins.begin(), joins.end());
    b.SetInsertPoint(header, header->begin());
    auto *last = b.CreatePHI(ty, 2, "last.way"), *previous = b.CreatePHI(ty, 2, "previous.way");
    last->addIncoming(none, entry);
    last->addIncoming(now, latch);
    previous->addIncoming(none, entry);
    previous->addIncoming(last, latch);
    branches.push_back({branch, last, previous, unsigned(ways.size())});
  }
}

BranchHistories::~BranchHistories() {
  for (Instruction *i : added)
    i->dropAllReferences();
  for (Instruction *i : added)
    i->eraseFromParent();
}

Expected<unsigned> splitLoop(Instruction &branch,
                             const std::set<std::pair<unsigned, unsigned>> &missing) {
  Function &f = *branch.getFunction();
  DominatorTree dt(f);
  LoopInfo loops(dt);
  Loop *loop = loops.getLoopFor(branch.getParent());
  BasicBlock *header = loop->getHeader(), *entry = loop->getLoopPreheader();
  if (!entry)
    return 1;
  branch.setMetadata(used, MDNode::get(f.getContext(), {}));
  std::vector<BasicBlock *> blocks(loop->block_begin(), loop->block_end());
  for (BasicBlock *bb : blocks) {
    if (!isa<UncondBrInst, CondBrInst, SwitchInst>(bb->getTerminator()))
      return 1;
    for (Instruction &i : *bb)
      if (i.getType()->isTokenTy() || isa<AllocaInst>(i))
        return 1;
  }
  // Registers that cross blocks live in memory while the blocks are copied.
  std::vector<PHINode *> phis;
  std::vector<Instruction *> crossing;
  for (BasicBlock &bb : f)
    for (PHINode &p : bb.phis())
      if (loop->contains(&bb) ||
          any_of(p.blocks(), [&](BasicBlock *from) { return loop->contains(from); }))
        phis.push_back(&p);
  std::vector<AllocaInst *> slots;
  auto at = f.getEntryBlock().getFirstInsertionPt();
  for (PHINode *p : phis)
    slots.push_back(DemotePHIToStack(p, at));
  for (BasicBlock *bb : blocks)
    for (Instruction &i : *bb)
      if (any_of(i.users(), [&](User *u) { return cast<Instruction>(u)->getParent() != bb; }))
        crossing.push_back(&i);
  for (Instruction *i : crossing)
    slots.push_back(DemoteRegToStack(*i, false, at));

  // A copy is a block, the way of the last iteration (none before the first
  // one ends) and the way of this one so far.
  constexpr unsigned first = ~0u;
  using Copy = std::tuple<BasicBlock *, unsigned, unsigned>;
  std::map<Copy, BasicBlock *> copies;
  std::vector<Copy> pending;
  auto copy = [&](BasicBlock *bb, unsigned last, unsigned now) {
    auto &to = copies[{bb, last, now}];
    if (!to) {
      ValueToValueMapTy map;
      to = CloneBasicBlock(bb, map, ".way", &f);
      for (Instruction &i : *to) {
        RemapDbgRecordRange(f.getParent(), i.getDbgRecordRange(), map,
                            RF_NoModuleLevelChanges | RF_IgnoreMissingLocals);
        RemapInstruction(&i, map, RF_NoModuleLevelChanges | RF_IgnoreMissingLocals);
      }
      pending.push_back({bb, last, now});
    }
    return to;
  };
  BasicBlock *never = BasicBlock::Create(f.getContext(), "never", &f);
  new UnreachableInst(f.getContext(), never);
  auto ways = waysOf(branch, *loop);
  entry->getTerminator()->replaceSuccessorWith(header, copy(header, first, 0));
  while (!pending.empty()) {
    auto [bb, last, now] = pending.back();
    pending.pop_back();
    Instruction *end = copies[{bb, last, now}]->getTerminator();
    for (unsigned n = 0; n < end->getNumSuccessors(); ++n) {
      BasicBlock *next = end->getSuccessor(n);
      if (!loop->contains(next))
        continue;
      unsigned way = bb == branch.getParent() ? ways.lookup(next) : now;
      end->setSuccessor(n, next != header              ? copy(next, last, way)
                           : missing.contains({last, way}) ? never
                                                       : copy(header, way, 0));
    }
  }
  unsigned headers = count_if(copies, [&](auto &c) { return std::get<0>(c.first) == header; });
  removeUnreachableBlocks(f);
  llvm::erase_if(slots, [](AllocaInst *a) { return !a; });
  DominatorTree promoted(f);
  PromoteMemToReg(slots, promoted);
  if (Error e = settleSplit(*f.getParent()))
    return std::move(e);
  return headers;
}

} // namespace vereda::ir
