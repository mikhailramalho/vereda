// Stage analysis: the objects one iteration of a loop may write, which the
// loop transition relation (walker.h, Transition) gives nondet contents in
// its pre-state while every other object keeps what the loop finds there
// (survey 2026-11-27-loop-transition-relation).
#pragma once
#include <llvm/ADT/SetVector.h>
#include <llvm/Analysis/LoopInfo.h>

namespace vereda::analysis {

// Safety induction needs an upper bound, not the precise destinations used
// for ranking. Roots refer only to values available in the header frame.
// An unknown destination includes private addresses passed through callers.
struct HeaderWrites {
  llvm::SmallSetVector<const llvm::Value *, 4> roots;
  llvm::SmallSetVector<const llvm::CallBase *, 2> sites;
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
  };
  llvm::SmallVector<Assignment, 4> assignments;
  struct Range {
    const llvm::Value *base;
    uint64_t offset, bytes;
  };
  llvm::SmallVector<Range, 4> ranges;
  bool unknown = false;
  bool releases = false;
  bool external = false;
  // An unaccounted model effect can write outside the call closure.
  bool implicitWrites = false;
  // A closure can bound the alphabet of opaque-call *provenance* only
  // when all other writes can remove edges but cannot introduce any.
  llvm::SmallSetVector<const llvm::Value *, 4> arguments;
  bool addsEdges = false;
};

HeaderWrites headerWrites(const llvm::Loop &loop);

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
  // Bodyless printf also havocs external state before its scalar %n stores.
  bool printfEffects = false;
  // Bodyless scanf has the same external havoc and explicit conversion stores.
  bool scanfEffects = false;
  // Inline asm needs a pointer-closed header havoc, including external state.
  bool asmEffects = false;
  bool asmExternal = false;
  // A generic bodyless call also changes external memory. Its argument roots
  // are validated separately. Readonly calls need no havoc.
  bool externalEffects = false;
  // Complete direct store destinations, when no other write can occur.
  llvm::SmallVector<const llvm::StoreInst *, 4> stores;
  bool directStoresOnly = true;
  bool scalarOnly = true;
  // Integer-typed stores can still copy pointer provenance. Generic external
  // header havoc requires that the loop cannot introduce such pointer edges.
  // Fresh scalar nondeterminism and callee formals proved scalar at every
  // loop call site do not introduce edges.
  bool mayStoreProvenance = false;
  bool mayCopyInitialisation = false;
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
// locals whose bytes and addresses cannot be observed.
bool framePrivateLocal(const llvm::AllocaInst *a);

// Recognize the constant, non-positional printf form handled by the walker.
// Append its %n destinations in format order. Other printf forms stay refused.
bool printfWrites(const llvm::CallBase &c,
                  llvm::SmallVectorImpl<const llvm::Value *> &targets);

// Recognize scalar and string targets of constant scanf-family formats.
// Strings require an independent whole-object havoc.
bool scanfWrites(const llvm::CallBase &c,
                 llvm::SmallVectorImpl<const llvm::Value *> &targets,
                 llvm::SmallVectorImpl<const llvm::Value *> &strings);

// Recognize calls using the generic bodyless-call summary. Argument roots
// still require the arbitrary header state's structural validation. Allocation
// and special model helpers are excluded, even with readonly attributes.
bool inductionExternal(const llvm::CallBase &c);

// Collect the complete write set before selecting the effect policy. With
// known objects only, retain the existing local/allocation/lifetime and
// readonly-call handling. Unplaced roots require runtime validation and
// reject allocation/lifetime effects and recursion. Callee formals map through
// every direct call site. Full-width integer addresses require fixed storage
// with every intermediate offset bounded within that storage. Address phis
// require every incoming root and reject cycles. Fixed-slot loads require
// runtime target closure and slot-stability validation; integer conversions
// of their targets remain refused. Resolved objects are havocked in full,
// just like direct known-object writes.
// Unknown writes always reject. Copies are not scalar-only and may reset
// initialization, as can copied load/argument results.
LoopWrites loopWrites(const llvm::Loop &l);

} // namespace vereda::analysis
