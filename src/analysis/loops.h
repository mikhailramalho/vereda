// Stage analysis: the loops the walker replaces by their effect instead of
// unrolling them (issue #36), after ESBMC's array loop summaries
// (esbmc/esbmc#10563). Such a loop exits only at its header, after a number
// of iterations SCEV computes, or at a block that reports a violation; its
// header phis have evaluable recurrences; and its body has no side effect but
// checks, nondet values and at most one store, to a[i] of an array of its
// own. Each iteration then depends only on its index, so the walker runs one
// iteration at a nondet index, which keeps every check, and writes the
// store's effect on the whole array at once. A loop that may not have this
// shape is unrolled as before. Count-only nests can compose invariant or
// affine outer-varying additive updates through inner exits. A store loop
// can contain small bounded inner loops, which the walker must unroll completely
// in its representative iteration.
#pragma once
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/PointerIntPair.h>
#include <llvm/Analysis/AssumptionCache.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/Analysis/ScalarEvolutionExpressions.h>
#include <llvm/Analysis/TargetLibraryInfo.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/Instructions.h>
#include <optional>

namespace vereda::analysis {

// Which ends of a path report a violation under the property checked; any
// other end of a path in a loop body stops the loop early, which a summary
// cannot express.
struct Counted {
  bool assertions; // assert, __VERIFIER_assert, __assert_fail, a bodyless reach_error
  bool traps;      // llvm.ubsantrap, a clang sanitizer check
  bool reachError; // reach_error by name, under unreach-call
  bool preconditions; // integer divisors and undefined count-zero arguments
};

// A read-only unit-stride search. The walker must also establish that a
// match exists before the index or the address can wrap.
struct FirstMatch {
  llvm::PHINode *index;
  bool preincrement; // the GEP uses index + 1, also the next phi value
  llvm::GetElementPtrInst *address;
  llvm::LoadInst *load;
  llvm::ConstantInt *target;
  llvm::BasicBlock *exit;
};

std::optional<FirstMatch> firstMatch(const llvm::Loop *l);

struct Summary {
  const llvm::SCEV *trips; // iterations of the body: the header's exit count
  llvm::BasicBlock *exit;  // where the header leaves the loop
  // The one store, if any, at {first,+,stride} with stride at least its
  // size, into an object no other access in the loop reads but at the same
  // address.
  llvm::StoreInst *store = nullptr;
  const llvm::SCEVAddRecExpr *address = nullptr;
  uint64_t stride = 0;
  bool nondet = false; // the body calls a __VERIFIER_nondet_ function
  llvm::ValueToSCEVMapTy recurrences; // additive header updates through inner loops
  bool boundedInner = false; // the walker must fully unroll small inner loops
};

class Loops {
public:
  Loops(llvm::Function &f, llvm::DominatorTree &dt, llvm::LoopInfo &li,
        const llvm::TargetLibraryInfoImpl &tlii, Counted counted, bool threads);
  llvm::ScalarEvolution &scev() { return se; }
  // l's summary, or null when l may not have the shape above.
  const Summary *summary(const llvm::Loop *l);
  // SCEV with l's recovered header recurrences substituted.
  const llvm::SCEV *evolution(llvm::Value *v, const llvm::Loop *l);

private:
  std::optional<Summary> match(const llvm::Loop *l);
  bool countsOnly(const llvm::Loop *l);
  const llvm::SCEV *atScope(llvm::Value *v, const llvm::Loop *l);
  bool callOk(const llvm::CallBase &c, unsigned depth, bool reads);
  bool sideEffectFree(const llvm::Instruction &inst, unsigned depth, bool reads);
  const llvm::Value *base(const llvm::Value *pointer, const llvm::Loop *l);

  llvm::TargetLibraryInfo tli;
  llvm::AssumptionCache ac;
  llvm::ScalarEvolution se;
  Counted counted;
  bool threads; // the program creates threads: no summaries
  llvm::DenseMap<const llvm::Loop *, std::optional<Summary>> cache;
  llvm::DenseMap<llvm::PointerIntPair<const llvm::Function *, 1, bool>, bool> calleeOk;
};

} // namespace vereda::analysis
