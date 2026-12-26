#include "analysis/termination.h"
#include "analysis/loops.h"
#include "analysis/recurrences.h"
#include "ir/callee.h"
#include "ir/pass_analyses.h"
#include "ir/recurrent.h"
#include "ir/debug.h"
#include "ir/load.h"
#include "util/log.h"

#include <llvm/ADT/BitVector.h>
#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/PostOrderIterator.h>
#include <llvm/Analysis/CFG.h>
#include <llvm/Analysis/ValueTracking.h>
#include <llvm/Demangle/Demangle.h>
#include <llvm/IR/ConstantRange.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InlineAsm.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/PatternMatch.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/KnownBits.h>
#include <llvm/Support/MathExtras.h>
#include <llvm/Transforms/InstCombine/InstCombine.h>
#include <llvm/Transforms/Scalar/SimplifyCFG.h>
#include <llvm/Transforms/Utils/Cloning.h>
#include <llvm/Transforms/Utils/Local.h>
#include <llvm/Transforms/Utils/PromoteMemToReg.h>

using namespace llvm;

namespace vereda::analysis {

namespace {
struct Prover {
  TargetLibraryInfoImpl tlii;
  // Some defined function's address is taken: a bodyless function given it
  // (qsort, atexit, pthread_create, signal) may call it.
  bool callbacks;
  DenseMap<const Function *, bool> visited{}; // false while on the call stack
  Termination result{};
  unsigned reentrySites = 0;
  bool countLoops = true;
  MDNode *verifierOrigin = nullptr;
  function_ref<bool(Loop &, DominatorTree &, LoopInfo &, Loops &, bool)> proveLoop = {};

  void visit(Function &entry, bool stopOnUnbounded = false);
  void call(CallBase &c, SmallVectorImpl<Function *> &callees);
  static void note(std::string &why, const Twine &reason) {
    if (why.empty())
      why = reason.str();
  }
};
} // namespace

// Bodyless functions that call no function of the program: the verifier
// builtins, Vereda's checks and helpers, the C library's ends of a run, and
// the allocator and the memory functions, which the walker models. Not
// __vereda_unknown_target, the target of an indirect call ir could not match,
// which may be a function of the program.
static bool callsNothing(StringRef name, unsigned args) {
  return name.starts_with("__VERIFIER_") || name.starts_with("__ubsan_handle_") ||
         name.starts_with("__vereda_check_") || ir::endsProcess(name) ||
         ir::reportsError(name, args) ||
         is_contained<StringRef>({"__vereda_havoc", "__vereda_object_size", "__vereda_library_held",
                                  "__vereda_c_locale",
                                  "__vereda_uninitialised", "__vereda_longjmp_unmatched",
                                  "__vereda_error_label", "__vereda_pclose_not_popen", "malloc",
                                  "calloc", "realloc", "free", "memcpy", "memmove", "memset"},
                                 name);
}

bool mayCallBack(const CallBase &c) {
  const Function *callee = ir::calledFunction(c);
  return callee && callee->isDeclaration() && !callee->isIntrinsic() &&
         !callsNothing(callee->getName(), c.arg_size()) && !ir::terminationExcludes(c);
}

// A jump the CFG does not show: a setjmp or longjmp ir did not lower, one it
// gave up on, a ucontext switch (setcontext resumes after getcontext), or the
// builtin and coroutine intrinsics.
static bool jumps(StringRef name) {
  return name.starts_with("llvm.eh.") || name.starts_with("llvm.coro.") ||
         ir::isSetjmpOrLongjmp(name) ||
         is_contained<StringRef>({"__vereda_longjmp_unsupported", "getcontext", "setcontext",
                                  "swapcontext"},
                                 name);
}

// llvm.used and llvm.compiler.used keep a function in the module without
// passing its address to a potential caller.
static bool callbackAddressTaken(const Function &f) {
  return f.hasAddressTaken(nullptr, /*IgnoreCallbackUses=*/false, /*IgnoreAssumeLikeCalls=*/true,
                           /*IgnoreLLVMUsed=*/true);
}

// Some defined function's address is taken in the IR, or in an inline asm's
// text (mov f@GOTPCREL(%rip), %rdi), which ir keeps the named function for.
static bool addressTaken(Module &m) {
  return any_of(m, [&m](Function &f) {
    if (!f.isDeclaration() && callbackAddressTaken(f))
      return true;
    return any_of(instructions(f), [&m](Instruction &inst) {
      auto *c = dyn_cast<CallBase>(&inst);
      auto *ia = c ? dyn_cast<InlineAsm>(c->getCalledOperand()) : nullptr;
      if (!ia)
        return false;
      SmallVector<StringRef, 8> names;
      SplitString(ia->getAsmString(), names, " \t\n\r;,()*$%+-:{}@");
      return any_of(names, [&m](StringRef name) {
        const Function *named = m.getFunction(name);
        return named && !named->isDeclaration();
      });
    });
  });
}

// Only this verifier builtin has blocking, rather than C undefined, failure.
static bool verifierAssume(const CallBase &call) {
  const Function *callee = ir::calledFunction(call);
  return callee && ir::plainCDeclaration(call, *callee) &&
         callee->getFunctionType() == call.getFunctionType() &&
         ir::assumeSignature(call, *callee);
}

// Clang can encode an i32 Boolean as (V & 1) ^ 1. Its nonzero test is
// exactly (V & 1) == 0. Keep V opaque and require both constants to be one;
// verifierAssume already requires a consistently typed i32 argument.
static Value *verifierCondition(Value *argument, IRBuilder<> &builder) {
  using namespace PatternMatch;
  Value *masked, *opaque;
  if (match(argument, m_c_Xor(m_Value(masked), m_One())) &&
      match(masked, m_c_And(m_Value(opaque), m_One())))
    return builder.CreateICmpEQ(masked, builder.getInt32(0));
  return builder.CreateICmpNE(argument, builder.getInt32(0));
}

// How the paths from a block go on: some end the run, some return from the
// function, and some may loop or do what the proof cannot follow.
enum Paths : unsigned { Ends = 1, Returns = 2, Unknown = 4 };

// The paths from b, through the calls they make (#361). A path ends where the
// process does or at a failed assert; it may also call bodyless functions and
// defined functions whose own paths are known. A cycle, recursion, a bare
// unreachable, a non-local jump or an indirect call makes it Unknown, and so
// does a path longer than the recursion allows.
static unsigned paths(const BasicBlock &b, DenseMap<const BasicBlock *, unsigned> &memo,
                      unsigned depth = 0) {
  if (depth > 1000)
    return Unknown;
  if (auto [it, fresh] = memo.try_emplace(&b, Unknown); !fresh)
    return it->second; // Unknown while on the stack: a cycle
  unsigned r = 0;
  for (const Instruction &inst : b) {
    auto *call = dyn_cast<CallInst>(&inst);
    if (!call)
      continue;
    const Function *callee = ir::calledFunction(*call);
    if (!callee || call->hasOperandBundles() ||
        (!callee->isDeclaration() && call->getFunctionType() != callee->getFunctionType()))
      return memo[&b] = Unknown;
    StringRef name = callee->getName();
    if (ir::recurrentEnd(*callee, call->arg_size()))
      return memo[&b] = Ends;
    // A bodyless function returns or blocks, either of which ends this path
    // (see call() below), as long as no handler of the program can run. A
    // jump may resume the loop; a false assume would be UB.
    if (callee->isDeclaration()) {
      if (jumps(name) || callee->getIntrinsicID() == Intrinsic::assume)
        return memo[&b] = Unknown;
      continue;
    }
    unsigned inner = paths(callee->getEntryBlock(), memo, depth + 1);
    if (inner & Unknown || !inner)
      return memo[&b] = Unknown;
    if (inner == Ends)
      return memo[&b] = Ends;
  }
  const Instruction *term = b.getTerminator();
  if (isa<ReturnInst>(term))
    r = Returns;
  else if (isa<CondBrInst, UncondBrInst, SwitchInst>(term))
    for (const BasicBlock *next : successors(&b))
      r |= paths(*next, memo, depth + 1);
  else
    r = Unknown;
  return memo[&b] = r;
}

// Every run that takes the edge into exit ends after finitely many steps, so
// for termination the branch may assume the other edge's condition. Returning
// from the entry function ends the run too; atexit or signal handlers could
// then run program code, but registering one takes a function's address,
// which the caller rules out.
static bool ends(const BasicBlock &exit, bool entry,
                 DenseMap<const BasicBlock *, unsigned> &memo) {
  unsigned r = paths(exit, memo);
  return r && !(r & Unknown) && (entry || r == Ends);
}

// Replace each branch with one side that ends the run by an assumption of the
// other side's condition, tagged as trusted, then drop the blocks only those
// sides reached. Branches in loops stay, as their ending side may be the exit
// that bounds the loop (a loop in main followed by return). Every branch is
// decided before any changes, as the memo holds blocks of all the functions.
static void assumeExits(ArrayRef<Function *> functions, const Function &entry, MDNode *origin) {
  DenseMap<const BasicBlock *, unsigned> memo;
  SmallVector<std::pair<CondBrInst *, unsigned>, 8> rewrites; // branch, kept successor
  for (Function *f : functions) {
    DominatorTree dt(*f);
    LoopInfo li(dt);
    for (BasicBlock &b : *f)
      if (auto *br = dyn_cast<CondBrInst>(b.getTerminator()); br && !li.getLoopFor(&b)) {
        bool first = ends(*br->getSuccessor(0), f == &entry, memo);
        if (first != ends(*br->getSuccessor(1), f == &entry, memo))
          rewrites.push_back({br, first ? 1u : 0u});
      }
  }
  for (auto [br, kept] : rewrites) {
    IRBuilder<> builder(br);
    Value *cond = br->getCondition();
    builder.CreateAssumption(kept ? builder.CreateNot(cond) : cond)
        ->setMetadata("vereda.verifier.assume", origin);
    builder.CreateBr(br->getSuccessor(kept))->setDebugLoc(br->getDebugLoc());
    br->getSuccessor(!kept)->removePredecessor(br->getParent());
    br->eraseFromParent();
  }
  for (Function *f : functions)
    removeUnreachableBlocks(*f);
}

// Both proof paths require an exact, nonvariadic nondeterministic declaration.
// The sentinel audit also permits pointer results.
static bool exactNondet(const CallInst &call, const Function &callee) {
  return ir::plainCDeclaration(call, callee) && !callee.isVarArg() &&
         callee.getFunctionType() == call.getFunctionType() &&
         ir::nondetSignature(call, callee);
}

// The proof copy may optimize only total integer operations. LLVM's UB
// reasoning about a load/store, division or poison could otherwise remove an
// infinite path, even if an inferred assume no longer survives the passes.
static bool totalIntegerSSA(const Function &f, const MDNode *origin) {
  if (!f.getReturnType()->isVoidTy() && !f.getReturnType()->isIntegerTy())
    return false;
  for (const Argument &arg : f.args())
    if (!arg.getType()->isIntegerTy())
      return false;
  for (const Instruction &inst : instructions(f)) {
    if (!ir::integerSSAOperands(inst))
      return false;
    if (auto *c = dyn_cast<CallInst>(&inst)) {
      const Function *callee = ir::calledFunction(*c);
      bool nondet = callee && c->getType()->isIntegerTy() && exactNondet(*c, *callee);
      bool trusted = origin && c->getIntrinsicID() == Intrinsic::assume &&
                     c->getMetadata("vereda.verifier.assume") == origin;
      if (c->isTailCall() || (!trusted && !nondet))
        return false;
    } else if (!isa<ICmpInst>(inst) && !ir::totalIntegerOpcode(inst)) {
      return false;
    }
  }
  return true;
}

// Use only bitvector transfers. General value tracking can also use facts
// such as pointer alignment or the impossibility of a poison shift.
static KnownBits indexBits(Value *v, unsigned depth = 0, Value *counter = nullptr,
                           const KnownBits *input = nullptr) {
  if (v == counter)
    return *input;
  unsigned width = v->getType()->getIntegerBitWidth();
  if (auto *c = dyn_cast<ConstantInt>(v))
    return KnownBits::makeConstant(c->getValue());
  auto *i = dyn_cast<Instruction>(v);
  if (!i || depth == 8)
    return KnownBits(width);
  auto operand = [&](unsigned n) { return indexBits(i->getOperand(n), depth + 1, counter, input); };
  switch (i->getOpcode()) {
  case Instruction::Select:
    // A conditional update must work on both arms.
    return operand(1).intersectWith(operand(2));
  case Instruction::ZExt: return operand(0).zext(width);
  case Instruction::SExt: return operand(0).sext(width);
  case Instruction::Trunc: return operand(0).trunc(width);
  case Instruction::And: return operand(0) & operand(1);
  case Instruction::Or: return operand(0) | operand(1);
  case Instruction::Xor: return operand(0) ^ operand(1);
  case Instruction::Add: return KnownBits::add(operand(0), operand(1));
  case Instruction::Sub: return KnownBits::sub(operand(0), operand(1));
  case Instruction::Mul: return KnownBits::mul(operand(0), operand(1));
  case Instruction::Shl:
    if (auto *count = dyn_cast<ConstantInt>(i->getOperand(1));
        count && count->getValue().ult(width))
      return KnownBits::shl(operand(0), operand(1));
    break;
  }
  return KnownBits(width);
}

// A private array can hold both the counter and its limit. Account for every
// use. Equal-width aligned accesses with conflicting known offset bits cannot
// overlap, even when an index wraps or is out of bounds.
static bool promoteInvariantCells(Function &f) {
  const DataLayout &dl = f.getDataLayout();
  // The walker advances offsets at pointer width. Do not mix that arithmetic
  // with a different GEP index width in this proof.
  if (dl.getIndexSizeInBits(0) != dl.getPointerSizeInBits(0))
    return false;
  DominatorTree dt(f);
  SmallVector<AllocaInst *, 8> slots;
  SmallVector<AllocaInst *, 8> objects;
  for (Instruction &inst : f.getEntryBlock())
    if (auto *a = dyn_cast<AllocaInst>(&inst); a && a->isStaticAlloca() && !a->getAddressSpace())
      objects.push_back(a);

  for (AllocaInst *a : objects) {
    auto size = a->getAllocationSize(dl);
    if (!size || size->isScalable())
      continue;
    unsigned bits = dl.getIndexSizeInBits(0);
    // Retain the exact expression separately from its known bits. Clang
    // often emits a fresh extension of the same index at each access.
    struct Term {
      Value *base;
      unsigned cast;
      unsigned width;
      APInt stride;
      bool operator==(const Term &) const = default;
    };
    struct Address {
      Value *ptr;
      APInt constant;
      KnownBits offset;
      SmallVector<Term, 2> terms;
      bool invariant = true;
    };
    struct Cell {
      Address address;
      SmallVector<LoadInst *, 4> loads;
      SmallVector<StoreInst *, 4> stores;
      SmallVector<StoreInst *, 2> partial;
    };
    SmallVector<Cell, 8> cells;
    SmallDenseMap<uint64_t, unsigned, 4> fixed;
    SmallVector<unsigned, 4> variable;
    SmallVector<std::pair<uint64_t, StoreInst *>, 8> fixedStores;
    auto fixedCell = [&](uint64_t pos) -> Cell & {
      auto [it, inserted] = fixed.try_emplace(pos, cells.size());
      if (inserted) {
        APInt value(bits, pos);
        cells.push_back({{a, value, KnownBits::makeConstant(value), {}}, {}, {}, {}});
      }
      return cells[it->second];
    };
    SmallVector<Instruction *, 2> starts, ends;
    Type *type = nullptr;
    SmallVector<Address, 8> addresses{
        {a, APInt(bits, 0), KnownBits::makeConstant(APInt(bits, 0)), {}}};
    auto collect = [&](const Address &address) {
      Value *ptr = address.ptr;
      const KnownBits &offset = address.offset;
      for (User *user : ptr->users()) {
        if (auto *gep = dyn_cast<GetElementPtrInst>(user)) {
          APInt delta(bits, 0);
          SmallMapVector<Value *, APInt, 4> variables;
          if (gep->getType()->isVectorTy() || gep->getPointerOperand() != ptr ||
              !gep->collectOffset(dl, bits, variables, delta))
            return false;
          Address next = address;
          next.ptr = gep;
          next.constant += delta;
          next.offset = KnownBits::add(offset, KnownBits::makeConstant(delta));
          for (const auto &[index, stride] : variables) {
            KnownBits value = indexBits(index).sextOrTrunc(bits);
            next.offset = KnownBits::add(
                next.offset, KnownBits::mul(value, KnownBits::makeConstant(stride)));
            Value *base = index;
            unsigned op = 0;
            if (isa<ZExtInst, SExtInst, TruncInst>(index)) {
              op = cast<Instruction>(index)->getOpcode();
              base = cast<Instruction>(index)->getOperand(0);
            }
            next.terms.push_back({base, op, index->getType()->getIntegerBitWidth(), stride});
            auto *inst = dyn_cast<Instruction>(base);
            next.invariant &= isa<Argument>(base) || (inst && inst->getParent() == &f.getEntryBlock());
          }
          if (next.offset.isConstant() &&
              (next.offset.isNegative() || next.offset.One.ugt(size->getFixedValue())))
            return false;
          addresses.push_back(std::move(next));
          continue;
        }
        if (auto *call = dyn_cast<CallInst>(user); call && ptr == a &&
            call->arg_size() == 1 && call->getArgOperand(0) == a &&
            call->getType()->isVoidTy() && !call->hasOperandBundles()) {
          if (call->getIntrinsicID() == Intrinsic::lifetime_start)
            starts.push_back(call);
          else if (call->getIntrinsicID() == Intrinsic::lifetime_end)
            ends.push_back(call);
          else if (!call->getCalledFunction() || !call->getCalledFunction()->isDeclaration() ||
                   call->getCalledFunction()->getName() != "__vereda_uninitialised")
            return false;
          continue;
        }
        auto *load = dyn_cast<LoadInst>(user);
        auto *store = dyn_cast<StoreInst>(user);
        if (!(load && load->isSimple()) &&
            !(store && store->getPointerOperand() == ptr && store->isSimple()))
          return false;
        Type *access = load ? load->getType() : store->getValueOperand()->getType();
        if (!access->isIntegerTy() || access->getIntegerBitWidth() % 8)
          return false;
        // Loads and variable accesses determine the cell width. Classify
        // fixed stores once that width is known, independent of use order.
        if (load || !offset.isConstant()) {
          if (type && type != access)
            return false;
          type = access;
        }
        uint64_t bytes = access->getIntegerBitWidth() / 8;
        if (bytes > size->getFixedValue())
          return false;
        if (offset.isConstant()) {
          uint64_t pos = offset.One.getZExtValue();
          if (pos % bytes || bytes > size->getFixedValue() - pos)
            return false;
          if (load)
            fixedCell(pos).loads.push_back(load);
          else
            fixedStores.emplace_back(pos, store);
          continue;
        }
        unsigned id = cells.size();
        if (!isPowerOf2_64(bytes) || Log2_64(bytes) > offset.countMinTrailingZeros())
          return false;
        for (unsigned other : variable) {
          const Address &prior = cells[other].address;
          if (address.constant == prior.constant && address.terms == prior.terms) {
            id = other;
            break;
          }
        }
        if (id == cells.size())
          variable.push_back(id);
        if (id == cells.size())
          cells.push_back({address, {}, {}, {}});
        if (load)
          cells[id].loads.push_back(load);
        else
          cells[id].stores.push_back(store);
      }
      return true;
    };
    bool valid = true;
    while (valid && !addresses.empty()) {
      Address address = addresses.pop_back_val();
      valid = collect(address);
    }
    if (!valid || !type)
      continue;
    uint64_t width = type->getIntegerBitWidth() / 8;
    for (auto [offset, store] : fixedStores) {
      uint64_t bytes = store->getValueOperand()->getType()->getIntegerBitWidth() / 8;
      uint64_t within = offset % width;
      if (bytes > width - within) {
        valid = false;
        break;
      }
      Cell &cell = fixedCell(offset - within);
      if (bytes == width)
        cell.stores.push_back(store);
      else
        cell.partial.push_back(store);
    }
    if (!valid)
      continue;
    for (Cell &cell : cells) {
      const Address &address = cell.address;
      const KnownBits &offset = address.offset;
      // A variable address must denote one cell throughout this invocation.
      // Unbounded addresses still participate in the alias audit below.
      if (!offset.isConstant() &&
          (!address.invariant || offset.getMaxValue().isNegative() ||
           offset.getMaxValue().ugt(size->getFixedValue() - width)))
        continue;
      // Include reads too. An unredirected alias would see stale memory.
      auto overlaps = [&](unsigned id) {
        const KnownBits &other = cells[id].address.offset;
        return &cells[id] != &cell && !(offset.One.intersects(other.Zero) ||
                                        offset.Zero.intersects(other.One));
      };
      if (any_of(variable, overlaps) ||
          (!offset.isConstant() && any_of(fixed, [&](auto &item) { return overlaps(item.second); })))
        continue;
      // Every read must follow a write in the same lifetime. Reject a
      // possible path from an end to a read, even across a loop backedge.
      if (cell.loads.empty() || !any_of(cell.stores, [&](StoreInst *store) {
            // If the full store does not dominate a partial write, some path
            // reaches that write without it. Every continuation to a load
            // must therefore cross the full store, which dominates the load.
            // Leave these unobservable partial writes on the original object.
            return all_of(cell.partial, [&](StoreInst *part) {
                     return dt.isReachableFromEntry(part->getParent()) && !dt.dominates(store, part);
                   }) &&
                   all_of(starts, [&](Instruction *s) { return dt.dominates(s, store); }) &&
                   all_of(cell.loads, [&](LoadInst *load) { return dt.dominates(store, load); });
          }) || any_of(ends, [&](Instruction *end) {
            return any_of(cell.loads, [&](LoadInst *load) {
              return isPotentiallyReachable(end, load);
            });
          }))
        continue;
      IRBuilder<> builder(&*f.getEntryBlock().getFirstInsertionPt());
      auto *slot = builder.CreateAlloca(type, nullptr, "termination.cell");
      slots.push_back(slot);
      for (LoadInst *load : cell.loads)
        load->setOperand(LoadInst::getPointerOperandIndex(), slot);
      for (StoreInst *store : cell.stores)
        store->setOperand(StoreInst::getPointerOperandIndex(), slot);
    }
  }
  if (slots.empty())
    return false;
  PromoteMemToReg(slots, dt);
  return true;
}

// The walker uses bitvectors rather than LLVM poison promises. Weaken only
// the copy, preserving debug locations and our unforgeable origin token.
static void weakenCopy(Function &f, MDNode *origin = nullptr) {
  f.setAttributes(AttributeList{});
  for (Instruction &inst : instructions(f)) {
    inst.dropPoisonGeneratingFlags();
    if (auto *call = dyn_cast<CallBase>(&inst)) {
      call->setAttributes(AttributeList{});
      if (Function *callee = ir::calledFunction(*call))
        callee->setAttributes(callee->isIntrinsic()
                                 ? Intrinsic::getAttributes(f.getContext(), callee->getIntrinsicID(),
                                                            callee->getFunctionType())
                                 : AttributeList{});
    }
    SmallVector<std::pair<unsigned, MDNode *>, 4> metadata;
    inst.getAllMetadataOtherThanDebugLoc(metadata);
    for (auto [kind, node] : metadata)
      if (!origin || kind != f.getContext().getMDKindID("vereda.verifier.assume") ||
          node != origin)
        inst.setMetadata(kind, nullptr);
  }
}

// Why an inline asm ir left in place may hide a loop from the proof and the
// walk, or nothing when it runs to its end and goes on at the next
// instruction: x86 AT&T code whose every statement is one of these.
// A move, a port read or write, a bit test or a subtract with borrow: none of
// them jumps, calls, loops or waits, and one that faults ends the run.
// A string instruction, alone or under a repeat prefix: each step takes one
// from the count register and the repeat ends at zero, so it ends after at
// most 2^64 steps. The walker gives an asm's register outputs unknown values
// and keeps memory as it is, so one that writes memory (ins, movs, stos)
// passes only where the asm says it writes memory, which the walker then
// makes unknown, or refuses under memory-safety checking.
// A call to a symbol the module does not define, as a call to a bodyless
// function: it returns or blocks, unless it may call back into the program.
// It may also write through what it is given, so it too passes only where
// the asm says it writes memory, but for the kernel's __get_user_N, which
// read user memory into registers and call nothing. No call passes while
// any asm of the module, reached or not, may define a symbol, nor with
// module-level asm, nor to a linker's __start_ or __stop_ symbol. A label, a directive, any other prefix (lock) or
// mnemonic and a control character are refused, so jumps and code in
// another section stay refused.
// This proof takes no fact about memory or a result across the asm.
static std::string refusedAsm(const CallBase &c, bool callbacks) {
  const std::string refused = "inline assembly";
  auto *ia = dyn_cast<InlineAsm>(c.getCalledOperand());
  if (!ia || !isa<CallInst>(c) || c.doesNotReturn() || c.hasOperandBundles() || ia->canThrow() ||
      ia->getDialect() != InlineAsm::AD_ATT || !c.getModule()->getTargetTriple().isX86() ||
      // The assembler ends a statement at a carriage return too.
      any_of(ia->getAsmString(), [](char ch) { return !isPrint(ch) && ch != '\t' && ch != '\n'; }))
    return refused;
  // As the walker has it (ir::registerOnlyAsm); an asm goto is refused above.
  bool writesMemory = any_of(ia->ParseConstraints(), [](const InlineAsm::ConstraintInfo &ci) {
    return (ci.Type == InlineAsm::isOutput && ci.isIndirect) ||
           (ci.Type == InlineAsm::isClobber && ci.Codes[0] == "{memory}");
  });
  bool repeat = false; // a repeat prefix waits for its string instruction
  SmallVector<StringRef, 8> statements;
  SplitString(ia->getAsmString(), statements, "\n;");
  for (StringRef statement : statements) {
    SmallVector<StringRef, 4> words;
    SplitString(statement, words, " \t");
    ArrayRef<StringRef> w(words);
    if (w.empty())
      continue;
    if (is_contained<StringRef>({"rep", "repe", "repz", "repne", "repnz"}, w[0])) {
      if (repeat)
        return refused;
      repeat = true;
      w = w.drop_front();
      if (w.empty())
        continue;
    }
    StringRef mnemonic = w[0];
    bool reads = is_contained<StringRef>({"outsb", "outsw", "outsl", "lodsb", "lodsw", "lodsl",
                                          "lodsq", "cmpsb", "cmpsw", "cmpsl", "cmpsq", "scasb",
                                          "scasw", "scasl", "scasq"},
                                         mnemonic);
    bool writes = is_contained<StringRef>({"insb", "insw", "insl", "movsb", "movsw", "movsl",
                                           "movsq", "stosb", "stosw", "stosl", "stosq"},
                                          mnemonic);
    if (reads || writes) {
      if (w.size() != 1 || (writes && !writesMemory))
        return refused;
      repeat = false;
      continue;
    }
    if (repeat)
      return refused;
    if (mnemonic == "call") {
      StringRef symbol = w.size() == 2 ? w[1] : "";
      const GlobalValue *defined = ir::asmSymbol(*c.getModule(), symbol);
      if (symbol.empty() || isDigit(symbol[0]) ||
          !all_of(symbol, [](char ch) { return isAlnum(ch) || ch == '_'; }) ||
          (defined && !defined->isDeclaration()) || jumps(symbol) ||
          // The linker points these at a section, which an asm may fill
          // with code.
          symbol.starts_with("__start_") || symbol.starts_with("__stop_") ||
          // ir keeps every asm that may define a symbol, reached or not.
          any_of(*c.getModule(), [](const Function &f) {
            return any_of(instructions(f), [](const Instruction &inst) {
              auto *other = dyn_cast<CallBase>(&inst);
              auto *text = other ? dyn_cast<InlineAsm>(other->getCalledOperand()) : nullptr;
              return text && ir::asmMayDefineSymbol(*text);
            });
          }))
        return refused;
      if (is_contained<StringRef>({"__get_user_1", "__get_user_2", "__get_user_4",
                                   "__get_user_8", "__get_user_X"},
                                  symbol))
        continue;
      if (!writesMemory)
        return refused;
      if (callbacks && !callsNothing(symbol, 0))
        return "call to " + symbol.str() + " from inline assembly";
      continue;
    }
    if (!is_contained<StringRef>({"mov", "movb", "movw", "movl", "movq", "inb", "inw", "inl",
                                  "outb", "outw", "outl", "bt", "btw", "btl", "btq", "sbb",
                                  "sbbb", "sbbw", "sbbl", "sbbq"},
                                 mnemonic))
      return refused;
  }
  return repeat ? refused : "";
}

void Prover::call(CallBase &c, SmallVectorImpl<Function *> &callees) {
  auto *callee = ir::calledFunction(c);
  std::string at = " at " + ir::location(c).display();
  // The loader certifies the original pointer's possible functions, but
  // leaves the walker's full dispatch chain intact. Other direct branches
  // are unreachable; its unknown fallthrough can only be null, which has
  // a safety property but cannot call back into a program function.
  if (ir::terminationExcludes(c))
    return;
  // ir lowers the inline assembly it knows; the walker gives the outputs of
  // the rest unknown values, or refuses one that may write memory.
  if (c.isInlineAsm()) {
    if (std::string why = refusedAsm(c, callbacks); !why.empty())
      note(result.unseen, why + at +
                              (why.starts_with("call to ")
                                   ? ", which may call a function whose address is taken"
                                   : ""));
    return;
  }
  // ir lowers indirect calls to direct ones.
  if (!callee)
    return note(result.unseen, "indirect call" + at);
  // This certificate needs an ordinary call with a matching signature.
  // The walker also models absent formals, but this proof does not bind them.
  if (isa<InvokeInst>(c) || (c.getFunctionType() != callee->getFunctionType() && !callee->isDeclaration()))
    return note(result.unseen, "invoke or call with a mismatched signature" + at);
  if (jumps(callee->getName()))
    return note(result.unseen, "non-local jump" + at);
  // ir's mark for an asm that may call or jump into the program, which it
  // sets from the asms it has before it lowers any (a bare label goes).
  if (callee->getName() == "__vereda_unsupported_asm_transfer")
    return note(result.unseen, "inline assembly" + at);
  // SCEV would take the condition as known, which C leaves undefined when false.
  if (callee->getIntrinsicID() == Intrinsic::assume &&
      (!verifierOrigin || c.getMetadata("vereda.verifier.assume") != verifierOrigin))
    return note(result.unbounded, "__builtin_assume" + at);
  if (!callee->isDeclaration()) {
    callees.push_back(callee);
    return;
  }
  // On the original walk, show possible re-entry even when an earlier
  // refusal already determines the verdict. Bound output on large modules.
  if (!countLoops && callbacks && reentrySites < 8 && mayCallBack(c) &&
      callbackAddressTaken(*c.getFunction())) {
    ++reentrySites;
    util::info() << "Possible callback re-entry into " << demangle(c.getFunction()->getName())
                 << " via " << demangle(callee->getName()) << at << "\n";
  }
  // A bodyless function that does not return blocks, which does not violate
  // termination (sv-benchmarks' properties/termination.md); one that calls
  // back into the program might run a loop of it.
  if (callbacks && mayCallBack(c))
    note(result.callback, "call to " + demangle(callee->getName()) + at +
                              ", which may call a function whose address is taken");
}

// These declarations only introduce a scalar value and write no memory.
static bool nondetValue(Instruction &i) {
  auto *call = dyn_cast<CallInst>(&i);
  Function *f = call ? call->getCalledFunction() : nullptr;
  return f && exactNondet(*call, *f) &&
         (call->getType()->isIntegerTy() || call->getType()->isPointerTy());
}

// An odd constant step across every path in the loop visits every residue
// modulo 2^width, regardless of the initial value. A single known exit point
// then gives a finite distance.
static bool oddStride(PHINode &counter, Loop &loop) {
  auto step = constantStep(counter, loop);
  return step && (*step)[0];
}

// Short-circuit joins may have a syntactic path to the latch whose boolean
// PHI is false on exactly that path. Remove the access block and propagate
// possible boolean values through the remaining acyclic iteration. Unknown
// conditions allow both edges, including undef/poison: no correlation between
// their uses is assumed. Losing correlations only adds bypass paths.
static bool compulsoryAccess(Loop &loop, DominatorTree &dt, BasicBlock *access) {
  auto *header = loop.getHeader(), *latch = loop.getLoopLatch();
  if (dt.dominates(access, latch))
    return true;
  if (!loop.isInnermost())
    return false;
  DenseMap<BasicBlock *, unsigned> degree;
  SmallVector<BasicBlock *> ready;
  for (BasicBlock *b : loop.blocks())
    for (BasicBlock *next : successors(b))
      if (next != header && loop.contains(next))
        ++degree[next];
  for (BasicBlock *b : loop.blocks())
    if (!degree.lookup(b))
      ready.push_back(b);
  DenseSet<std::pair<BasicBlock *, BasicBlock *>> edges;
  DenseMap<Value *, unsigned> booleans;
  auto values = [&](Value *v) {
    if (auto *c = dyn_cast<ConstantInt>(v))
      return c->isZero() ? 1u : 2u;
    auto it = booleans.find(v);
    return it == booleans.end() ? 3u : it->second;
  };
  unsigned processed = 0;
  while (!ready.empty()) {
    BasicBlock *b = ready.pop_back_val();
    ++processed;
    bool reachable = b == header;
    for (BasicBlock *pred : predecessors(b))
      if (b != header && edges.contains({pred, b}))
        reachable = true;
    reachable &= b != access;
    for (PHINode &phi : b->phis()) {
      if (!phi.getType()->isIntegerTy(1) || b == header)
        continue;
      unsigned possible = 0;
      for (unsigned i = 0; i < phi.getNumIncomingValues(); ++i)
        if (edges.contains({phi.getIncomingBlock(i), b}))
          possible |= values(phi.getIncomingValue(i));
      booleans[&phi] = possible;
    }
    auto *branch = b->getTerminator();
    auto *conditional = dyn_cast<CondBrInst>(branch);
    if (!conditional && !isa<UncondBrInst>(branch))
      return false;
    unsigned possible = conditional ? values(conditional->getCondition()) : 3;
    for (unsigned i = 0; i < branch->getNumSuccessors(); ++i) {
      BasicBlock *next = branch->getSuccessor(i);
      if (reachable && (!conditional || (possible & (i ? 1u : 2u))))
        edges.insert({b, next});
      if (next != header && loop.contains(next) && !--degree[next])
        ready.push_back(next);
    }
  }
  return processed == loop.getNumBlocks() && !edges.contains({latch, header});
}

// The size of the object a pointer's base lies in, when the program fixes it.
static std::optional<uint64_t> fixedExtent(const SCEV *base, const DataLayout &dl) {
  auto *unknown = dyn_cast<SCEVUnknown>(base);
  const Value *object = unknown ? getUnderlyingObject(unknown->getValue(), 0) : nullptr;
  std::optional<TypeSize> size;
  if (auto *a = dyn_cast_or_null<AllocaInst>(object))
    size = a->getAllocationSize(dl);
  else if (auto *g = dyn_cast_or_null<GlobalVariable>(object); g && g->hasDefinitiveInitializer())
    size = dl.getTypeAllocSize(g->getValueType());
  if (!size || size->isScalable())
    return std::nullopt;
  return size->getFixedValue();
}

// Accesses on every iteration whose address moves by a fixed nonzero step can
// end the loop, as the termination property permits assuming that accesses
// stay in bounds. SCEV gives the step modulo 2^w, w being the pointer width,
// from wrapping arithmetic. With g the largest power of two that divides the
// step, an endless run gives each access every address congruent to its first
// modulo g. If the accesses together touch every residue, the run touches
// address zero, which no object holds. Otherwise the access also reaches an
// offset of at least 2^w - g, so an object known to be no larger ends the loop.
// Inner loops and callees are proved on their own.
static bool leavesObject(Loop &loop, DominatorTree &dt, ScalarEvolution &se) {
  auto &dl = loop.getHeader()->getModule()->getDataLayout();
  unsigned width = dl.getPointerSizeInBits(0);
  if (!loop.getLoopLatch() || dl.getIndexSizeInBits(0) != width)
    return false;
  struct Access {
    const SCEVAddRecExpr *address;
    uint64_t bytes;
  };
  SmallVector<Access> accesses;
  for (BasicBlock *block : loop.blocks()) {
    size_t before = accesses.size();
    for (Instruction &inst : *block) {
      Value *pointer = getLoadStorePointerOperand(&inst);
      if (!pointer || inst.isVolatile() || inst.isAtomic() ||
          pointer->getType()->getPointerAddressSpace())
        continue;
      TypeSize bytes = dl.getTypeStoreSize(getLoadStoreType(&inst));
      auto *rec = dyn_cast<SCEVAddRecExpr>(se.getSCEV(pointer));
      // Each use of an undef may be another value, which SCEV takes as one.
      if (!bytes.isScalable() && !bytes.isZero() && rec && rec->getLoop() == &loop &&
          rec->isAffine() && !se.containsUndefs(rec) &&
          se.isKnownNonZero(rec->getStepRecurrence(se)))
        accesses.push_back({rec, bytes.getFixedValue()});
    }
    if (accesses.size() != before && !compulsoryAccess(loop, dt, block))
      accesses.truncate(before);
  }
  return any_of(accesses, [&](const Access &first) {
    // A step that is not a constant has g at most 2^(w-1).
    auto *step = dyn_cast<SCEVConstant>(first.address->getStepRecurrence(se));
    APInt gap = step ? APInt::getOneBitSet(width, step->getAPInt().countr_zero())
                     : APInt::getSignMask(width);
    if (auto extent = fixedExtent(se.getPointerBase(first.address), dl);
        extent && (-gap).uge(*extent))
      return true;
    if (!step)
      return false;
    SmallVector<std::pair<uint64_t, uint64_t>> touched; // residue, bytes
    uint64_t total = 0;
    for (const Access &other : accesses)
      if (auto *delta = dyn_cast<SCEVConstant>(se.getMinusSCEV(other.address, first.address))) {
        touched.push_back({(delta->getAPInt() & (gap - 1)).getZExtValue(), other.bytes});
        total += other.bytes;
      }
    if (gap.ugt(total))
      return false;
    uint64_t residues = gap.getZExtValue();
    BitVector covered(residues);
    for (auto [residue, bytes] : touched)
      for (uint64_t i = 0; i < std::min(bytes, residues); ++i)
        covered.set((residue + i) % residues);
    return covered.all();
  });
}

// Prove that v cannot equal bad at a use (or on a phi edge). Translate
// equalities backwards through modular shifts. A descending outer index,
// for example, cannot wrap to INT_MAX on a backedge guarded by i >= 0.
static bool excludes(Value *v, const APInt &bad, BasicBlock *at, BasicBlock *to,
                     DominatorTree &dt, Function &entry, unsigned &budget) {
  if (!budget || !isa<Instruction, Argument, ConstantInt>(v))
    return false;
  --budget;
  if (auto *c = dyn_cast<ConstantInt>(v))
    return c->getValue() != bad;
  for (auto *node = dt.getNode(at); node; node = node->getIDom()) {
    auto *bb = node->getBlock();
    auto *br = dyn_cast<CondBrInst>(bb->getTerminator());
    if (!br || br->getSuccessor(0) == br->getSuccessor(1))
      continue;
    auto *cmp = dyn_cast<ICmpInst>(br->getCondition());
    if (!cmp || cmp->getOperand(0) != v)
      continue;
    auto *c = dyn_cast<ConstantInt>(cmp->getOperand(1));
    if (!c)
      continue;
    unsigned impossible = ICmpInst::compare(bad, c->getValue(), cmp->getPredicate()) ? 1 : 0;
    auto *dest = br->getSuccessor(impossible);
    if ((bb == at && dest == to) || dt.dominates(BasicBlockEdge(bb, dest), at))
      return true;
  }
  if (auto *op = dyn_cast<BinaryOperator>(v)) {
    auto *c = dyn_cast<ConstantInt>(op->getOperand(1));
    if (!c || (op->getOpcode() != Instruction::Add && op->getOpcode() != Instruction::Sub))
      return false;
    APInt delta = op->getOpcode() == Instruction::Add ? c->getValue() : -c->getValue();
    return excludes(op->getOperand(0), bad - delta, op->getParent(), nullptr, dt, entry, budget);
  }
  if (auto *phi = dyn_cast<PHINode>(v)) {
    for (unsigned i = 0; i < phi->getNumIncomingValues(); ++i)
      if (!excludes(phi->getIncomingValue(i), bad, phi->getIncomingBlock(i), phi->getParent(),
                    dt, entry, budget))
        return false;
    return phi->getNumIncomingValues() != 0;
  }
  auto *arg = dyn_cast<Argument>(v);
  if (!arg || arg->getParent() == &entry || !arg->getParent()->hasOneUse())
    return false;
  auto *call = dyn_cast<CallInst>(*arg->getParent()->user_begin());
  if (!call || call->getCalledFunction() != arg->getParent() || call->getFunction() != &entry ||
      call->getFunctionType() != arg->getParent()->getFunctionType())
    return false;
  DominatorTree caller(entry);
  return excludes(call->getArgOperand(arg->getArgNo()), bad, call->getParent(), nullptr,
                  caller, entry, budget);
}

// A nonzero translation visits one residue class modulo gcd(delta,
// 2^width). A circular exit interval at least that long hits every class.
static bool reachesExit(const APInt &delta, const ConstantRange &exit) {
  return !delta.isZero() && (exit.getUpper() - exit.getLower()).getActiveBits() > delta.countr_zero();
}

// Compute the affine backedge map on just the dependencies of the
// tested phi. A row's null key is its constant. Every coefficient and
// operation is at the original machine width.
static bool affineOrbit(Loop &loop, PHINode *counter, ConstantRange exit) {
  auto *header = loop.getHeader(), *latch = loop.getLoopLatch();
  if (!latch || counter->getParent() != header || exit.isEmptySet() || exit.isFullSet())
    return false;
  unsigned width = exit.getBitWidth();
  using Row = DenseMap<PHINode *, APInt>;
  using Map = DenseMap<PHINode *, Row>;
  Map update;
  SmallVector<PHINode *> pending{counter};
  unsigned budget = 65536;
  auto add = [](Row &row, PHINode *p, const APInt &c) {
    auto [it, inserted] = row.try_emplace(p, c);
    if (!inserted)
      it->second += c;
    if (it->second.isZero())
      row.erase(it);
  };
  while (!pending.empty()) {
    PHINode *p = pending.pop_back_val();
    if (update.contains(p))
      continue;
    Row &row = update[p];
    SmallVector<std::pair<Value *, APInt>> work{
        {p->getIncomingValueForBlock(latch), APInt(width, 1)}};
    while (!work.empty()) {
      if (!budget--)
        return false;
      auto [v, scale] = work.pop_back_val();
      if (auto *c = dyn_cast<ConstantInt>(v)) {
        add(row, nullptr, c->getValue() * scale);
        continue;
      }
      if (auto *phi = dyn_cast<PHINode>(v)) {
        if (phi->getParent() != header)
          return false;
        add(row, phi, scale);
        continue;
      }
      auto *op = dyn_cast<BinaryOperator>(v);
      if (!op)
        return false;
      auto *a = op->getOperand(0), *b = op->getOperand(1);
      auto *k = dyn_cast<ConstantInt>(b);
      if (op->getOpcode() == Instruction::Add || op->getOpcode() == Instruction::Sub) {
        work.emplace_back(a, scale);
        work.emplace_back(b, op->getOpcode() == Instruction::Add ? scale : -scale);
      } else if (k && op->getOpcode() == Instruction::Mul) {
        work.emplace_back(a, scale * k->getValue());
      } else if (k && op->getOpcode() == Instruction::Shl && k->getValue().ult(width)) {
        work.emplace_back(a, scale.shl(k->getZExtValue()));
      } else {
        return false;
      }
    }
    for (const auto &[q, c] : row)
      if (q)
        pending.push_back(q);
  }

  // After 2^k iterations the observed coordinate may become a pure
  // translation, even when individual steps depend on rotating counters.
  // If an execution were infinite, it would take arbitrarily many such
  // blocks and hit the exit at one of their boundaries.
  for (unsigned power = 0; power < width; ++power) {
    const auto &r = update.find(counter)->second;
    auto x = r.find(counter), d = r.find(nullptr);
    if (r.size() == 2 && x != r.end() && x->second.isOne() && d != r.end() &&
        reachesExit(d->second, exit))
      return true;
    Map square;
    for (const auto &[p, row] : update) {
      Row &out = square[p];
      for (const auto &[q, coeff] : row) {
        if (!q) {
          add(out, nullptr, coeff);
          continue;
        }
        for (const auto &[v, n] : update.find(q)->second) {
          if (!budget--)
            return false;
          add(out, v, coeff * n);
        }
      }
    }
    if (square == update)
      break;
    update = std::move(square);
  }
  return false;
}

// A scalar global or a global pointer initialized with a fresh stack address
// can carry a ranking cell through direct helper calls. Audit all effects
// after publication. At joins require identical cumulative increments, so a
// skipped update or a store that resets the counter defeats the proof.
static bool cellOrbit(Loop &loop, LoadInst &test, ConstantRange exit, Function &entry) {
  auto *header = loop.getHeader();
  if (loop.getLoopPreheader() != &entry.getEntryBlock() || test.getParent() != header ||
      exit.isEmptySet() || exit.isFullSet() || !test.isSimple())
    return false;
  auto width = exit.getBitWidth();
  if (width % 8 != 0)
    return false;

  // Either a direct scalar global cell or a stack alloca published via a global pointer.
  GlobalVariable *directGlobal = dyn_cast<GlobalVariable>(test.getPointerOperand());
  GlobalVariable *slot = nullptr;
  StoreInst *publish = nullptr;
  LoadInst *address = nullptr;
  if (directGlobal) {
    if (directGlobal->isDeclaration() || directGlobal->getValueType() != test.getType() ||
        directGlobal->getAddressSpace() || directGlobal->isThreadLocal() ||
        directGlobal->isConstant())
      return false;
  } else {
    address = dyn_cast<LoadInst>(test.getPointerOperand());
    slot = address ? dyn_cast<GlobalVariable>(address->getPointerOperand()) : nullptr;
    if (!slot || slot->isDeclaration() || slot->getValueType() != address->getType() ||
        slot->getAddressSpace() || slot->isThreadLocal() || slot->isConstant() ||
        address->getParent() != header)
      return false;
  }
  auto isCell = [&](Value *v) {
    if (directGlobal)
      return v == directGlobal;
    auto *p = dyn_cast<LoadInst>(v);
    return p && p->isSimple() && p->getPointerOperand() == slot &&
           p->getType() == address->getType() &&
           (p->getParent() != &entry.getEntryBlock() || (publish && publish->comesBefore(p)));
  };
  if (!directGlobal) {
    if (!isCell(address))
      return false;
    for (auto &i : entry.getEntryBlock()) {
      if (nondetValue(i))
        continue;
      if (auto *intr = dyn_cast<IntrinsicInst>(&i);
          intr && (intr->getIntrinsicID() == Intrinsic::stackrestore ||
                   intr->getIntrinsicID() == Intrinsic::lifetime_end))
        return false;
      auto *s = dyn_cast<StoreInst>(&i);
      if (s && s->isSimple() && s->getPointerOperand() == slot) {
        auto *a = dyn_cast<AllocaInst>(s->getValueOperand());
        if (!a || !a->isStaticAlloca() || a->getAddressSpace() || publish ||
            a->getAllocationSize(entry.getDataLayout()) != TypeSize::getFixed(width / 8))
          return false;
        publish = s;
      } else if (publish && (isa<CallBase>(i) || i.mayWriteToMemory())) {
        if (!s || !s->isSimple() || s->getValueOperand()->getType() != test.getType() ||
            (s->getPointerOperand() != publish->getValueOperand() && !isCell(s->getPointerOperand())))
          return false;
      }
    }
    if (!publish)
      return false;
  }

  // Record v = initial cell + offset modulo the cell width. In a
  // helper the optimizer can sink stores through a PHI, leaving each
  // branch with just the load and the arithmetic.
  using Offsets = DenseMap<Value *, APInt>;
  auto increment = [&](Instruction &i, APInt &delta, Offsets &offsets, CallInst *site = nullptr) {
    auto actual = [&](Value *v) -> Value * {
      auto *arg = dyn_cast<Argument>(v);
      return site && arg ? site->getArgOperand(arg->getArgNo()) : v;
    };
    if (nondetValue(i))
      return true;
    if (isa<CallBase>(i))
      return false;
    if (auto *s = dyn_cast<StoreInst>(&i)) {
      auto it = offsets.find(s->getValueOperand());
      if (!s->isSimple() || !isCell(actual(s->getPointerOperand())) || it == offsets.end())
        return false;
      delta = it->second;
      return true;
    }
    if (i.mayWriteToMemory())
      return false;
    if (i.getType() != test.getType())
      return true;
    if (auto *load = dyn_cast<LoadInst>(&i)) {
      if (load->isSimple() && isCell(actual(load->getPointerOperand())))
        offsets.try_emplace(load, delta);
    } else if (i.getOpcode() == Instruction::Add || i.getOpcode() == Instruction::Sub) {
      Value *x = i.getOperand(0), *y = actual(i.getOperand(1));
      if (i.getOpcode() == Instruction::Add && isa<ConstantInt>(actual(x))) {
        y = actual(x);
        x = i.getOperand(1);
      }
      auto it = offsets.find(x);
      auto *step = dyn_cast<ConstantInt>(y);
      if (it != offsets.end() && step) {
        APInt change = step->getValue();
        if (i.getOpcode() == Instruction::Sub)
          change.negate();
        offsets.try_emplace(&i, it->second + change);
      }
    } else if (site && isa<PHINode>(i)) {
      std::optional<APInt> merged;
      for (Value *v : i.operands()) {
        auto it = offsets.find(v);
        if (it == offsets.end() || (merged && *merged != it->second))
          return true;
        merged = it->second;
      }
      if (merged)
        offsets.try_emplace(&i, *merged);
    }
    return true;
  };
  // A join must have one accumulated delta. Returning different deltas
  // could let a caller alternate between orbits that miss the exit.
  auto helper = [&](CallInst &call, APInt &delta) {
    auto *f = call.getCalledFunction();
    if (!f || f->isDeclaration() || f->isVarArg() || call.hasOperandBundles() ||
        f->getFunctionType() != call.getFunctionType() ||
        f->getCallingConv() != call.getCallingConv())
      return false;
    for (Argument &arg : f->args())
      if ((!arg.getType()->isIntegerTy() && !arg.getType()->isPointerTy()) ||
          arg.hasPassPointeeByValueCopyAttr() || call.paramHasAttr(arg.getArgNo(), Attribute::ByVal))
        return false;
    Offsets offsets;
    DenseMap<BasicBlock *, APInt> incoming;
    incoming.try_emplace(&f->getEntryBlock(), delta);
    SmallPtrSet<BasicBlock *, 8> seen;
    std::optional<APInt> result;
    for (auto *block : ReversePostOrderTraversal<Function *>(f)) {
      seen.insert(block);
      APInt next = incoming.find(block)->second;
      for (auto &i : *block)
        if (!increment(i, next, offsets, &call))
          return false;
      if (succ_empty(block)) {
        if (!isa<ReturnInst>(block->getTerminator()) || (result && *result != next))
          return false;
        result = next;
      }
      for (auto *succ : successors(block)) {
        auto [it, fresh] = incoming.try_emplace(succ, next);
        if (seen.contains(succ) || (!fresh && it->second != next))
          return false;
      }
    }
    if (!result)
      return false;
    delta = *result;
    return true;
  };
  DenseMap<BasicBlock *, APInt> before;
  before.try_emplace(header, width, 0);
  SmallVector<BasicBlock *> work{header};
  while (!work.empty()) {
    auto *bb = work.pop_back_val();
    APInt delta = before.find(bb)->second;
    Offsets offsets;
    for (auto &i : *bb) {
      if (auto *call = dyn_cast<CallInst>(&i); call && !nondetValue(i)) {
        if (!helper(*call, delta))
          return false;
      } else if (!increment(i, delta, offsets)) {
        return false;
      }
      if (bb == header && !delta.isZero())
        return false;
    }
    for (auto *succ : successors(bb)) {
      if (succ == header) {
        if (!reachesExit(delta, exit))
          return false;
      } else if (loop.contains(succ)) {
        auto [it, fresh] = before.try_emplace(succ, delta);
        if (fresh)
          work.push_back(succ);
        else if (it->second != delta)
          return false;
      }
    }
  }
  return true;
}

// Pull the exit region back through the update one counter bit at a
// time. Low result bits depend only on low inputs for modular arithmetic.
// At each split, discard images incompatible with the exit and prefer a
// preimage that forces a required output bit. Follow both extremal paths
// (low bits first) when the abstract preimage leaves choices open.
//
// Losing precision may miss an interior solution. Only an image wholly
// disjoint from the continuation proves termination, with the remaining
// counter bits, all other registers and the incoming edge arbitrary.
static bool exitPreimage(ArrayRef<Value *> updates, Value *counter, const ConstantRange &allowed,
                         bool sign) {
  const auto exit = allowed.inverse();
  const auto required = exit.toKnownBits();
  bool split = false;
  auto lift = [&](bool upper) {
    KnownBits prefix(counter->getType()->getIntegerBitWidth());
    for (unsigned bit = 0; bit < prefix.getBitWidth(); ++bit) {
      auto image = [&](bool one) {
        KnownBits input = prefix;
        (one ? input.One : input.Zero).setBit(bit);
        auto bits = indexBits(updates.front(), 0, counter, &input);
        for (Value *v : updates.drop_front())
          bits = bits.intersectWith(indexBits(v, 0, counter, &input));
        return bits;
      };
      auto zero = image(false), one = image(true);
      auto lo = ConstantRange::fromKnownBits(zero, sign);
      auto hi = ConstantRange::fromKnownBits(one, sign);
      if (lo.intersectWith(allowed).isEmptySet() || hi.intersectWith(allowed).isEmptySet())
        return true;

      auto possible = [&](const KnownBits &bits, const ConstantRange &range) {
        return !bits.One.intersects(required.Zero) && !bits.Zero.intersects(required.One) &&
               !range.intersectWith(exit).isEmptySet();
      };
      bool low = possible(zero, lo), high = possible(one, hi);
      if (!low && !high)
        return false;
      if (low && high) {
        // Prefer an image forcing a superset of the required bits.
        auto forced = [&](const KnownBits &bits) {
          return (bits.One & required.One) | (bits.Zero & required.Zero);
        };
        auto a = forced(zero), b = forced(one);
        low = b.isSubsetOf(a);
        high = a.isSubsetOf(b);
        if (low == high) {
          split = true;
          high = upper;
        }
      }
      (high ? prefix.One : prefix.Zero).setBit(bit);
    }
    return false;
  };
  return lift(false) || (split && lift(true));
}

static bool orbitExit(Loop &loop, ICmpInst &cmp, ICmpInst::Predicate pred) {
  auto *lhs = cmp.getOperand(0);
  auto *latch = loop.getLoopLatch();
  // A header register need not be a counter itself. An infinite run
  // takes every back edge into the header test, so an update that
  // forces the next test to fail also rules out an infinite run.
  if (auto *tested = dyn_cast<PHINode>(lhs); tested && tested->getParent() == loop.getHeader())
    lhs = tested->getIncomingValueForBlock(latch);
  if (!lhs->getType()->isIntegerTy())
    return false;
  // Require a single counter preimage for every incoming edge. Never
  // expand a header PHI again, which would mix different iterations.
  SmallVector<Value *> updates;
  if (auto *join = dyn_cast<PHINode>(lhs); join && join->getParent() != loop.getHeader())
    append_range(updates, join->incoming_values());
  else if (isa<BinaryOperator, SelectInst, CastInst>(lhs))
    updates.push_back(lhs);
  if (updates.empty())
    return false;
  const bool sign = ICmpInst::isSigned(pred);
  auto rhs = ConstantRange::fromKnownBits(indexBits(cmp.getOperand(1)), sign);
  auto allowed = ConstantRange::makeAllowedICmpRegion(pred, rhs);
  if (allowed.isFullSet())
    return false;
  for (auto &phi : loop.getHeader()->phis()) {
    if (!phi.getType()->isIntegerTy() || !oddStride(phi, loop))
      continue;
    // Both the current and next counter visit every residue.
    if (exitPreimage(updates, &phi, allowed, sign) ||
        exitPreimage(updates, phi.getIncomingValueForBlock(latch), allowed, sign))
      return true;
  }
  return false;
}

// All these ranks concern the iterations that reach the header test.
// Other loops in the body must be proved independently.
static bool orbitRank(Loop &l, DominatorTree &dt, Function &entry) {
  auto *header = l.getHeader(), *latch = l.getLoopLatch();
  auto *br = dyn_cast<CondBrInst>(header->getTerminator());
  if (!latch || !br || l.contains(br->getSuccessor(0)) == l.contains(br->getSuccessor(1)))
    return false;
  auto *cmp = dyn_cast<ICmpInst>(br->getCondition());
  if (!cmp)
    return false;
  auto pred = l.contains(br->getSuccessor(0)) ? cmp->getPredicate() : cmp->getInversePredicate();
  if (orbitExit(l, *cmp, pred))
    return true;
  if (auto *limit = dyn_cast<ConstantInt>(cmp->getOperand(1))) {
    auto exit = ConstantRange::makeExactICmpRegion(ICmpInst::getInversePredicate(pred),
                                                   limit->getValue());
    if (auto *phi = dyn_cast<PHINode>(cmp->getOperand(0)); phi && affineOrbit(l, phi, exit))
      return true;
    if (auto *load = dyn_cast<LoadInst>(cmp->getOperand(0)); load && cellOrbit(l, *load, exit, entry))
      return true;
  }
  // An inclusive upper bound excluding the maximum gives a fixed exit
  // even if the bound itself changes on each iteration.
  bool swapped = pred == ICmpInst::ICMP_SGE || pred == ICmpInst::ICMP_UGE;
  if (!swapped && pred != ICmpInst::ICMP_SLE && pred != ICmpInst::ICMP_ULE)
    return false;
  auto *counter = dyn_cast<PHINode>(cmp->getOperand(swapped ? 1 : 0));
  if (!counter || counter->getParent() != header || !counter->getType()->isIntegerTy())
    return false;
  if (!oddStride(*counter, l))
    return false;
  unsigned width = counter->getType()->getIntegerBitWidth();
  unsigned budget = 64;
  APInt max = ICmpInst::isSigned(pred) ? APInt::getSignedMaxValue(width)
                                       : APInt::getMaxValue(width);
  return excludes(cmp->getOperand(swapped ? 0 : 1), max, header, nullptr, dt, entry, budget);
}

// Whether l terminates without a ranking: SCEV counts it.
static bool boundedAlone(Loop &l, Loops &loops) {
  return !isa<SCEVCouldNotCompute>(loops.scev().getSymbolicMaxBackedgeTakenCount(&l));
}

void Prover::visit(Function &entry, bool stopOnUnbounded) {
  SmallVector<std::pair<Function *, bool>, 16> work{{&entry, false}};
  while (!work.empty()) {
    if (stopOnUnbounded && !result.unbounded.empty())
      return;
    auto [f, leaving] = work.pop_back_val();
    if (leaving) {
      visited[f] = true;
      continue;
    }
    if (auto it = visited.find(f); it != visited.end()) {
      if (!it->second)
        note(result.unbounded, "recursion through " + demangle(f->getName()));
      continue;
    }
    visited[f] = false;
    work.push_back({f, true});
    DominatorTree dt(*f);
    LoopInfo li(dt);
    // ir makes every cycle a natural loop; one that is not would escape LoopInfo.
    ReversePostOrderTraversal<Function *> rpot(f);
    if (containsIrreducibleCFG<BasicBlock *>(rpot, li))
      note(result.unseen, "irreducible control flow in " + demangle(f->getName()));
    if (countLoops) {
      Loops loops(*f, dt, li, tlii, {}, false);
      bool freshProof = true;
      for (Loop *l : li.getLoopsInPreorder())
        if (!boundedAlone(*l, loops) && !orbitRank(*l, dt, entry) &&
            !(leavesObject(*l, dt, loops.scev()) && (result.leavesObject = true)) &&
            !(proveLoop && proveLoop(*l, dt, li, loops, std::exchange(freshProof, false)))) {
          note(result.unbounded, "SCEV cannot bound the loop at " +
                                     ir::location(l->getStartLoc(), f->getName()).display());
          if (stopOnUnbounded)
            return;
        }
    }
    SmallVector<Function *, 8> callees;
    for (Instruction &inst : instructions(*f))
      if (auto *c = dyn_cast<CallBase>(&inst))
        call(*c, callees);
    for (Function *callee : reverse(callees))
      work.push_back({callee, false});
  }
}

Termination termination(Function &entry, function_ref<bool(Loop &, DominatorTree &, LoopInfo &, Loops &, bool)> proveLoop) {
  Module &m = *entry.getParent();
  Prover p{TargetLibraryInfoImpl(m.getTargetTriple()), addressTaken(m)};
  // ir keeps them all, used or not.
  if (any_of(m.global_values(), [](GlobalValue &g) { return ir::runsAtLoad(g); }))
    Prover::note(p.result.unseen, "constructors, destructors or ifuncs");
  // Module-level assembly can list functions in those sections too
  // (.pushsection .init_array), where no global shows them.
  if (!m.getModuleInlineAsm().empty())
    Prover::note(p.result.unseen, "module-level assembly");
  // Audit the original reachable program before optimizing a proof copy. In
  // particular an unreachable builtin assume, callback or recursive call must
  // not disappear and turn a refusal into a proof.
  p.countLoops = false;
  p.visit(entry);
  Prover::note(p.result.unbounded, p.result.unseen);
  Prover::note(p.result.unbounded, p.result.callback);
  if (!p.result.unbounded.empty())
    return p.result;

  // Count loops on the original.
  auto counted = [&] {
    p.proveLoop = proveLoop;
    p.visited.clear();
    p.countLoops = true;
    p.visit(entry);
    Prover::note(p.result.unbounded, p.result.unseen);
    Prover::note(p.result.unbounded, p.result.callback);
    return p.result;
  };
  bool hasAssumptions = any_of(p.visited, [](const auto &item) {
    return any_of(instructions(*item.first), [](const Instruction &inst) {
      auto *call = dyn_cast<CallBase>(&inst);
      return call && verifierAssume(*call);
    });
  });
  // A branch into a run's end gives an assumption too, unless exit or a
  // signal may run a handler of the program.
  if (!hasAssumptions && p.callbacks)
    return counted();
  auto copy = CloneModule(m);
  // Existing declarations must not lend caller-written UB promises to an
  // intrinsic inserted by our builder or by the optimization passes.
  for (Function &f : *copy)
    if (f.isIntrinsic())
      f.setAttributes(Intrinsic::getAttributes(f.getContext(), f.getIntrinsicID(), f.getFunctionType()));
  MDNode *origin = MDNode::getDistinct(copy->getContext(), {});
  Function *main = copy->getFunction(entry.getName());
  SmallVector<Function *, 16> functions;
  for (const auto &item : p.visited) {
    Function *f = copy->getFunction(item.first->getName());
    functions.push_back(f);
    weakenCopy(*f);
    for (auto it = inst_begin(f), end = inst_end(f); it != end;) {
      Instruction &inst = *it++;
      auto *call = dyn_cast<CallInst>(&inst);
      if (!call || !verifierAssume(*call))
        continue;
      IRBuilder<> builder(call);
      auto *assumption = builder.CreateAssumption(
          verifierCondition(call->getArgOperand(0), builder));
      assumption->setMetadata("vereda.verifier.assume", origin);
      call->eraseFromParent();
    }
  }
  if (!p.callbacks)
    assumeExits(functions, *main, origin);
  // The functions the copy's entry still reaches.
  SmallVector<Function *, 16> reached{main};
  SmallPtrSet<Function *, 16> seen{main};
  for (size_t i = 0; i < reached.size(); ++i)
    for (Instruction &inst : instructions(*reached[i]))
      if (auto *call = dyn_cast<CallInst>(&inst))
        if (Function *callee = ir::calledFunction(*call);
            callee && !callee->isDeclaration() && seen.insert(callee).second)
          reached.push_back(callee);
  bool trusted = any_of(reached, [&](Function *f) {
    return any_of(instructions(*f), [&](const Instruction &inst) {
      return inst.getMetadata("vereda.verifier.assume") == origin;
    });
  });
  // Mem2reg may collapse a phi of undef writes to one invariant undef.
  // The walker instead chooses a fresh value per use. Promoting one function
  // must not unlock a count using such a constant in another function. Check
  // the entire reached copy before changing any cell; retain the old routes
  // when this additional proof is unavailable.
  auto definedOperands = [](Function *f) {
    return all_of(instructions(*f), [](const Instruction &inst) {
      return all_of(inst.operands(), [](const Value *operand) {
        return !isa<Constant>(operand) || isGuaranteedNotToBeUndefOrPoison(operand);
      });
    });
  };
  auto hasStackCell = [](Function *f) {
    return any_of(f->getEntryBlock(), [](Instruction &i) {
      auto *a = dyn_cast<AllocaInst>(&i);
      return a && a->isStaticAlloca() && !a->getAddressSpace();
    });
  };
  if (any_of(reached, hasStackCell) && all_of(reached, definedOperands)) {
    // Promote disjoint invariant stack cells on an independent copy.
    ValueToValueMapTy map;
    auto loopCopy = CloneModule(*copy, map);
    MDNode *loopOrigin = MDNode::getDistinct(copy->getContext(), {});
    bool loopPromoted = false, copyValid = true;
    for (Function *f : reached) {
      Function *g = cast<Function>(map.lookup(f));
      for (Instruction &inst : instructions(*f))
        if (inst.getMetadata("vereda.verifier.assume") == origin)
          cast<Instruction>(map.lookup(&inst))->setMetadata("vereda.verifier.assume", loopOrigin);
      if (hasStackCell(g) && promoteInvariantCells(*g)) {
        loopPromoted = true;
        copyValid = definedOperands(g);
      }
      if (!copyValid)
        break;
      weakenCopy(*g, loopOrigin);
    }
    if (loopPromoted && copyValid && all_of(reached, [&](Function *f) {
          return !verifyFunction(*cast<Function>(map.lookup(f)));
        })) {
      Prover raw{TargetLibraryInfoImpl(loopCopy->getTargetTriple()), p.callbacks};
      raw.result = p.result;
      raw.verifierOrigin = loopOrigin;
      raw.visit(*cast<Function>(map.lookup(main)), true);
      Prover::note(raw.result.unbounded, raw.result.unseen);
      Prover::note(raw.result.unbounded, raw.result.callback);
      if (raw.result.unbounded.empty())
        return raw.result;
    }
  }
  if (!trusted)
    return counted();
  if (any_of(reached, [&](Function *f) { return !totalIntegerSSA(*f, origin); })) {
    // Ask SCEV without the optimization passes, retaining memory operations
    // and using only the verified assumptions on this proof copy.
    bool memory = any_of(reached, [](Function *f) {
      return any_of(instructions(*f), [](const Instruction &inst) {
        return isa<AllocaInst, GetElementPtrInst, LoadInst, StoreInst, MemIntrinsic>(inst);
      });
    });
    if (trusted && memory) {
      Prover raw{TargetLibraryInfoImpl(copy->getTargetTriple()), p.callbacks};
      raw.result = p.result;
      raw.verifierOrigin = origin;
      raw.visit(*main, true);
      Prover::note(raw.result.unbounded, raw.result.unseen);
      Prover::note(raw.result.unbounded, raw.result.callback);
      if (raw.result.unbounded.empty())
        return raw.result;
    }
    return counted();
  }
  {
    // Simplify the short-circuit condition before SCEV reads assumptions. All
    // analyses below are constructed afresh on this copy, never on walked IR.
    ir::PassAnalyses analyses;
    FunctionPassManager passes;
    passes.addPass(SimplifyCFGPass());
    passes.addPass(InstCombinePass());
    for (Function *f : reached) {
      passes.run(*f, analyses.functions);
      weakenCopy(*f, origin);
    }
  }
  Termination audited = p.result;
  p.visited.clear();
  p.countLoops = true;
  p.verifierOrigin = origin;
  p.visit(*main);
  if (!p.result.unbounded.empty()) {
    // Keep the existing fallback's inclusive-bound rewrites and diagnostics.
    p.result = audited;
    p.verifierOrigin = nullptr;
    return counted();
  }
  Prover::note(p.result.unbounded, p.result.unseen);
  Prover::note(p.result.unbounded, p.result.callback);
  return p.result;
}

} // namespace vereda::analysis
