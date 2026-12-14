// Stage analysis: the loops the walker replaces by their effect instead of
// unrolling them (issue #36), after ESBMC's array loop summaries
// (esbmc/esbmc#10563). Such a loop exits only at its header, after a number
// of iterations SCEV computes, or at a block that reports a violation; its
// header phis have evaluable recurrences. For a writing loop the walker
// must first prove that each iteration changes only its own element and
// reads no other iteration's element. Its checks and exact final store
// then describe every iteration. Unsupported effects keep normal unrolling.
// Count-only nests can compose invariant or affine outer-varying additive
// updates through inner exits.
#pragma once
#include <llvm/ADT/DenseMap.h>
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

struct Summary {
  const llvm::SCEV *trips; // iterations of the body: the header's exit count
  llvm::BasicBlock *exit;  // where the header leaves the loop
  // All writes must use this integer type. An affine address gives a
  // proposed element layout. Otherwise derive it from the symbolic walk.
  llvm::Type *element = nullptr;
  const llvm::SCEVAddRecExpr *address = nullptr;
  uint64_t stride = 0;
  bool checkSpan = false; // prove trips * stride fits at loop entry
  bool proveFrame = false; // the access proof did not fold statically
  llvm::SmallVector<llvm::Function *, 2> nestedCallees;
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
  struct Body;
  bool callOk(const llvm::CallBase &c, unsigned depth, Body &body);
  bool collect(llvm::Instruction &inst, unsigned depth, Body &body);
  const llvm::Value *base(const llvm::Value *pointer, const llvm::Loop *l);

  llvm::TargetLibraryInfo tli;
  llvm::AssumptionCache ac;
  llvm::ScalarEvolution se;
  Counted counted;
  bool threads; // the program creates threads: no summaries
  llvm::DenseMap<const llvm::Loop *, std::optional<Summary>> cache;
};

} // namespace vereda::analysis
