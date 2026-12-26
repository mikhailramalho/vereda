// Stage analysis: the loops the walker replaces by their effect instead of
// unrolling them (issue #36), after ESBMC's array loop summaries
// (esbmc/esbmc#10563). SCEV supplies the number of backedges to an exit.
// In a loop without an exit the walker checks the proposed period against
// the actual transition, with the same body audit as for finite loops.
// For a writing loop the walker must first prove that each iteration changes its own element or tile and
// reads no other iteration's element. A complete write-only tile can wrap
// because only the final writer matters. Its checks and exact final store
// then describe every iteration. Unsupported effects keep normal unrolling.
#pragma once
#include <llvm/ADT/DenseMap.h>
#include <functional>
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
  bool assertions; // assert, __VERIFIER_assert, __assert_fail, error calls
  bool traps;      // llvm.ubsantrap, a clang sanitizer check
  bool preconditions; // integer divisors and undefined count-zero arguments
  // Resolved by the same dispatcher that records the program checks.
  enum class Call { Ordinary, Predicate, Violation };
  std::function<Call(const llvm::Function &, unsigned)> call;
  bool dereferences = false; // pointer access and lifetime checks
};

// One coordinate denotes a complete visit, a tuple of nested visits,
// or a residue modulo a proved period. The final partial visit, when
// present, executes in the original control flow at the endpoint.
struct IterationDomain {
  // A single iteration number names a tuple of header visits. Each
  // stream supplies the footprint whose values the ordinary summary binds.
  struct Coordinates {
    struct Axis {
      llvm::Loop *loop;
      uint64_t count;
    };
    struct Stream {
      const llvm::SCEV *start;
      uint64_t bytes, align, stride, cells;
      const llvm::LoadInst *read;
      // Inside out, the count and displacement in physical cells.
      // Empty when the logical iteration already is the physical index.
      llvm::SmallVector<std::pair<uint64_t, uint64_t>, 2> projection;
    };
    llvm::SmallVector<Axis, 2> axes;
    llvm::SmallVector<Stream, 0> streams;
    uint64_t size = 1;
  };
  const llvm::SCEV *trips = nullptr; // complete iterations or one full period
  llvm::BasicBlock *exit = nullptr;  // null for an exitless periodic loop
  bool finalVisit = false; // the exit test runs after the header
  std::optional<Coordinates> coordinates;
};

struct Summary : IterationDomain {
  // The walker unrolls small scalar loops at constant indices.
  static constexpr uint64_t UnrolledChecks = 256;
  // SCEV treats a signed quotient evaluated in the header as unknown.
  llvm::BinaryOperator *quotient = nullptr;
  // Each access in a memory domain, with its address in the enclosing
  // caller. A callee instruction can occur at several call sites.
  struct Access {
    llvm::Instruction *instruction;
    const llvm::SCEV *address;
  };
  llvm::SmallVector<Access, 4> accesses;
  // All writes must use this integer type. An affine address gives a
  // proposed element layout. Otherwise derive it from the symbolic walk.
  llvm::Type *element = nullptr;
  const llvm::SCEVAddRecExpr *address = nullptr;
  uint64_t stride = 0;
  bool descending = false; // requires a separate last-writer proof
  bool checkSpan = false; // prove trips * stride fits at loop entry
  // One private integer cell updated on every iteration. The walker must
  // prove its recurrence before replacing a visit to this loop.
  llvm::StoreInst *reduction = nullptr;
  bool proveFrame = false; // the access proof did not fold statically
  llvm::SmallVector<llvm::Function *, 2> nestedCallees;
  // A path can stop without reporting a violation. Only a proof may use
  // the completed loop, whose stores dominate every back edge.
  bool filtered = false;
  bool nondet = false; // the body calls a __VERIFIER_nondet_ function
  // An accumulator of a read-only loop. The walker proves that an iteration
  // adds an amount that does not depend on it.
  llvm::PHINode *fold = nullptr;
  // A branch, check, address or call in the body can see the accumulator.
  bool observed = false;
  // A read-only reduction with a proof of its transition at an arbitrary
  // index. A scanned element may supply an extremal bound at the exit.
  llvm::PHINode *bounded = nullptr;
  const llvm::SCEVAddRecExpr *scan = nullptr;
  // An overflow-checked fold: the change of each iteration lies in the
  // signed range [low, high], one bit wider than the accumulator, which
  // bounds each partial total.
  bool checked = false, checkSigned = false;
  llvm::APInt low, high;
  // Exact final state for a pure loop with a constant transition count.
  llvm::ValueToSCEVMapTy finalValues;
};

class Loops {
public:
  Loops(llvm::Function &f, llvm::DominatorTree &dt, llvm::LoopInfo &li,
        const llvm::TargetLibraryInfoImpl &tlii, Counted counted, bool threads);
  Loops(llvm::DominatorTree &dt, llvm::ScalarEvolution &se, Counted counted, bool threads);
  llvm::ScalarEvolution &scev() { return se; }
  // State as a function of the iteration, also available when the
  // control or memory effects prevent a complete loop summary.
  const llvm::SCEV *evolution(const llvm::Loop *l, llvm::Value *v);
  // l's summary, or null when l may not have the shape above.
  const Summary *summary(const llvm::Loop *l);

  std::optional<Summary> writerDomain(llvm::Loop *l);

private:
  std::optional<Summary> match(const llvm::Loop *l, const llvm::Loop *leaf = nullptr);
  struct Body;
  bool callOk(const llvm::CallBase &c, unsigned depth, Body &body);
  bool collect(llvm::Instruction &inst, unsigned depth, Body &body);
  const llvm::Value *base(const llvm::Value *pointer, const llvm::Loop *l);

  llvm::DominatorTree &dt;
  struct Evolution {
    llvm::TargetLibraryInfo tli;
    llvm::AssumptionCache ac;
    llvm::ScalarEvolution se;
    Evolution(llvm::Function &f, llvm::DominatorTree &dt, llvm::LoopInfo &li,
              const llvm::TargetLibraryInfoImpl &tlii)
        : tli(tlii, &f), ac(f), se(f, tli, ac, dt, li) {}
  };
  std::unique_ptr<Evolution> owned;
  llvm::ScalarEvolution &se;
  Counted counted;
  bool threads; // the program creates threads: no summaries
  llvm::DenseMap<const llvm::Loop *, std::optional<Summary>> cache;
  llvm::DenseMap<const llvm::Loop *, llvm::ValueToSCEVMapTy> corrections;
};

// The address as SCEV gives it, with each extension of a recurrence that does
// not wrap moved into the recurrence. SCEV keeps an extension it built before
// it knew that.
const llvm::SCEV *addressOf(llvm::ScalarEvolution &se, const llvm::Value *pointer);

} // namespace vereda::analysis
