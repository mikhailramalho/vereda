// Stage analysis: complete may-write sets for arbitrary loop headers and
// explicit effects for bounded termination tails and invariant discovery.
#pragma once
#include <llvm/ADT/SetVector.h>
#include <llvm/Analysis/LoopInfo.h>

namespace vereda::analysis {
class ModuleAnalyses;

class PointsTo;

// The store puts the same representation byte back at its source.
bool selfByteCopy(const llvm::StoreInst &store);

// Modeled declarations that leave existing memory untouched.
bool writesNothing(llvm::StringRef name, unsigned args);

// Check simultaneous SSA assignments of two header pointers. Both
// origin graphs must already be closed over null and fresh allocations
// in the same innermost loop with no release or unknown effects.
bool distinctGenerations(const llvm::Loop &loop, const llvm::PHINode &left,
                         const llvm::PHINode &right);

// Field alternatives for a closed set of fresh allocation origins.
// The caller checks that the header pointer is a PHI/select of these sites
// or null and that the loop has no nested iterations or lifetime effects.
llvm::SmallVector<const llvm::Value *, 4>
generationValues(const llvm::Loop &loop, const llvm::DominatorTree &dt,
                 const llvm::LoadInst &load,
                 const llvm::SmallPtrSetImpl<const llvm::CallBase *> &sites,
                 uint64_t extent, uint64_t field);

// Safety steps and transitions share this upper bound on all earlier writes.
// Roots refer only to values available in the header frame.
// An unknown destination includes private addresses passed through callers.
struct HeaderWrites {
  llvm::SmallSetVector<const llvm::Value *, 4> roots;
  llvm::SmallSetVector<const llvm::CallBase *, 2> sites;
  llvm::SmallSetVector<const llvm::CallBase *, 2> modifiedSites;
  // Captured locals of descendant calls. Admission excludes allocation
  // instructions in their own loops. Each prior activation has
  // returned at the header; the summary identities are permanently dead.
  llvm::SmallSetVector<const llvm::AllocaInst *, 2> stackSites;
  // Speculative invariant pointer loads. All their sources must be
  // disjoint from the final destination union, including their own targets.
  struct Slot {
    const llvm::Value *base;
    uint64_t offset;
    const llvm::LoadInst *load;
  };
  llvm::SmallVector<Slot, 4> slots;
  // Whole-slot stores of a global address, null or a fresh allocation.
  // Their sources bound the targets of later indirect writes.
  struct Assignment {
    const llvm::GlobalVariable *base;
    uint64_t offset;
    const llvm::Value *value;
    llvm::SmallVector<const llvm::CallBase *, 2> origins;
  };
  llvm::SmallVector<Assignment, 4> assignments;
  struct Range {
    const llvm::Value *base;
    uint64_t offset, bytes;
  };
  llvm::SmallVector<Range, 4> ranges;
  bool unknown = false;
  // Includes realloc declarations and releases in transitively called bodies.
  llvm::SmallSetVector<const llvm::CallBase *, 2> releaseSites;
  bool releases() const { return !releaseSites.empty(); }
  bool external = false;
  // Opaque calls may change the library locale unless their contract excludes
  // it.
  bool changesLocale = false;
  // An unaccounted model effect can write outside the call closure.
  bool implicitWrites = false;
  // A closure can bound the alphabet of opaque-call *provenance* only
  // when all other writes can remove edges but cannot introduce any.
  // An argument starts at a saved header value. Follow the offsets in
  // reverse order, loading a pointer at each step.
  struct ArgumentPath {
    const llvm::Value *base;
    llvm::SmallVector<uint64_t, 2> offsets;
  };
  llvm::SmallVector<ArgumentPath, 4> arguments;
  bool addsEdges = false;
};

HeaderWrites headerWrites(const llvm::Loop &loop);
HeaderWrites headerWritesWithPointsTo(const llvm::Loop &loop, const PointsTo *pt,
                                      ModuleAnalyses *shared = nullptr);

// Explicit accesses of the step, including those in direct callees. For
// an exact replay the caller first excludes implicit and unknown effects.
llvm::SmallVector<const llvm::Instruction *, 8> headerAccesses(const llvm::Loop &loop);

struct LoopWrites {
  // Globals and allocas of the loop's function made before the loop. Locals
  // made in the loop or in a callee do not belong to its pre-state.
  llvm::SmallSetVector<const llvm::Value *, 4> objects;
  // Other underlying pointer values, bound in the loop's own frame. The
  // walker must prove they remain current and invariant and place every
  // possible destination before changing the pre-state.
  llvm::SmallSetVector<const llvm::Value *, 4> pointerRoots;
  // Fixed header-frame slots supplying pointer loads. Each slot is
  // read speculatively; all target alternatives and slot stability must be
  // validated before havoc, just as for loads directly from globals.
  struct PointerSlot {
    const llvm::Value *object;
    uint64_t offset;
    const llvm::LoadInst *load;
  };
  llvm::SmallVector<PointerSlot, 4> pointerSlots;
  // A callee formal was lifted through call-site actuals. Even a union of
  // known objects or private locals must retain the extended policy.
  bool usesMappedRoots = false;
  // Inline asm needs a pointer-closed header havoc, including external state.
  bool asmEffects = false;
  // A generic bodyless call also changes external memory. Its argument roots
  // are validated separately. Readonly calls need no havoc.
  bool externalEffects = false;
  // Complete direct store destinations, when no other write can occur.
  llvm::SmallVector<const llvm::StoreInst *, 4> stores;
  bool directStoresOnly = true;
};

// Recognize a full-width integer round trip bounded within one static local.
// This proves its destination, not that the address stays private.
const llvm::AllocaInst *frameLocalAddress(const llvm::Value *v);

// Recognize the address operand of a non-atomic volatile load or store.
bool volatileAddressUse(const llvm::Use *u);

// Test all capture components, including returns, under the walker's
// semantics for volatile stack accesses.
bool localAddressCaptured(const llvm::AllocaInst *a);

// Capture proof allowing bounded integer round trips and stores into frame
// locals whose bytes and addresses cannot be observed, following exact
// arguments into direct callees.
bool framePrivateLocal(const llvm::AllocaInst *a, ModuleAnalyses *shared = nullptr);

// Recognize calls using the generic bodyless-call summary. Argument roots
// still require the arbitrary header state's structural validation. Allocation
// and special model helpers are excluded, even with readonly attributes.
bool inductionExternal(const llvm::CallBase &c);

// Check bounded termination certificates only. The walker needs exposed
// destinations and affine store candidates here. HeaderWrites determines
// the full memory effect even when a certificate applies.
LoopWrites loopWrites(const llvm::Loop &l);

} // namespace vereda::analysis
