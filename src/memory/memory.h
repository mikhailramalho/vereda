// Stage memory: (object, offset) pointers and byte-addressed memory (plan,
// section 4.4). A pointer is one bitvector: a 32-bit object id above a
// pointer-width offset. Memory is one byte array indexed by that pointer,
// plus a provenance array giving, per byte, the object of a stored pointer.
// Fresh ranges are disjoint, with a bump chain when order is unobserved
// and every observable order admitted otherwise. Reused heap and stack
// extents instead exclude live objects. Addresses matter for ptrtoint,
// inttoptr, ordered pointer comparison and comparison with a pointer outside
// the program. Layout constraints hold only on paths where the object
// exists.
//
// Object 0, at base 0, is null at offset 0 and the memory outside the
// program at any other (issue #137): its offset is the address. Only heap objects
// can start in the first page. An address there that decodes to object 0
// is invalid for dereference. A pointer the program did not make
// (a call without a body returns one, main gets
// argv, a nondet or undef pointer) is an integer address converted to a
// pointer, and fromAddress gives an object only if the program exposed its
// address (stored it, passed it on, converted it to an integer, compared it:
// the walker decides); any other address is in object 0. So a store through
// such a pointer cannot reach an object the program kept to itself. Bytes
// nothing wrote (uninitialised memory, or havocked memory that held no
// pointer) hold integers, so a pointer read from them is converted the same
// way. Those the environment wrote (the outside memory and argv at the
// start, what a call without a body or __VERIFIER_nondet_memory writes)
// have a provenance of their own, otherwise an integer's: a pointer read
// from them is null or past the first page, as a fresh outside one.
//
// A byte written at a constant pointer stays in the state's map of known
// bytes and reaches the arrays only when an access at a pointer that may
// alias it needs them (plan, section 4.2: a load from a known store). Most
// scalar globals and locals at a fixed address then never touch the arrays.
// At a join, an object whose two sides hold different values that multiply,
// divide or take a remainder goes to the arrays, so that the solver works on
// that arithmetic only where a read needs it; so does one whose two sides
// differ in many bytes, which one choice of arrays joins more cheaply than a
// choice per byte.
//
// Backing writes to a known object not reached by an unresolved write give
// it arrays of its own. Unrelated objects then do not inherit its stored
// arithmetic or lambda equations.
// Joins with an unpartitioned state use that state's shared arrays; writes
// through symbolic object IDs update every candidate partition too.
// A fill that covers a whole object of at least MinSeparate bytes (memset,
// calloc, a zeroed global) gives the object arrays of its own, constant
// arrays of the fill byte, indexed like the shared ones (plan, section 4.4:
// one array per partition, here per object). A read or write at a pointer
// whose object is not constant chooses among them by object id.
//
// An object the walker picks with own() (an array indexed at a symbolic
// offset whose address does not escape, issue #71) has arrays of its own
// from the start, indexed by the offset alone: stores to other objects stay
// out of its chain, and the solver compares pointer-width indices, not the
// object id too. It starts from fixed nondet arrays of its own, which also
// stand for its bytes on a path that has not created it yet. One that the
// walker finds read and written only as whole iN at multiples of N/8 bytes
// (issue #107) has a data array of N-bit elements, indexed by offset / (N/8),
// and no provenance array, as no pointer is stored there: a load or store of
// iN at a symbolic offset is one select or store. Its known bytes move to the
// array an element at a time, and an access through an unknown pointer that
// may hit it reads or writes one byte of an element.
//
// A summarised loop (issue #36) leaves the object it wrote with arrays that
// are lambdas over the ones before (terms.h): a read of an element the loop
// wrote reduces to the value its iteration stored there.
// Non-escaping struct arrays can partition disjoint fields into storage-only
// objects. Loads and stores project source offsets into those arrays; source
// pointers, sizes and read-only checks still refer to the original object.
// Its backing arrays retain padding and fields not accessed by the program.
#pragma once
#include "encode/terms.h"
#include "util/addresses.h"
#include "memory/cellmap.h"
#include <camada/camada.h>
#include <llvm/ADT/BitVector.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/DataLayout.h>
#include <llvm/IR/Module.h>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace vereda::memory {

struct State {
  encode::Term data; // pointer -> byte
  encode::Term prov; // pointer -> object id of a stored pointer's byte
  using Cell = memory::Cell;
  // Bytes at constant (object, offset), newer than data and prov. Copies of
  // the state share it (cellmap.h).
  CellMap known;
  // Objects with arrays of their own, at key (object id, 0): its data and
  // provenance arrays, indexed by the whole pointer or, for an object
  // given them by own(), by the offset. For an object of elements, its
  // element array and the constant provenance of an integer.
  CellMap separate;
  // Byte-level initialisation state, populated only when Memory::trackInit is true.
  encode::Term init;
  Trie<encode::Term> knownInit;
  Trie<encode::Term> objInit;
  Trie<bool> initFlushed;
  // Object id -> whether the path freed the object, a constant array of
  // false at first (issue #30). An object is live where it exists and is
  // not dead.
  encode::Term dead;
  // No lifetime store can affect an object above this candidate-id bound.
  // Copies and joins retain it alongside the array, including stack lifetimes.
  uint64_t deadThrough = 0;
  // Only an array built from the all-live initial state and accounted
  // lifetime stores can use the per-object summary. An arbitrary replacement
  // array falls back to the exact read.
  encode::Term trackedDead;
  // Whether a heap block, zero-byte ones included, has been released.
  encode::Term heapFreed;
  // Concrete SC agreement marks. Copies share a bitmap until a write; semantic
  // writes remove objects and path joins intersect the sets.
  using SCForwarding = llvm::BitVector;
  std::shared_ptr<SCForwarding> scForwardable;
  // Proof-only modular sum, over the whole elements in [0,end), of weight,
  // a term over the symbol element.
  // A fingerprint makes unregistered memory changes drop the relation.
  struct PredicateCount {
    uint64_t id;
    encode::Term base, end, count, valid;
    llvm::Type *type;
    std::vector<uint64_t> stores;
    encode::Term element, weight;
    encode::Term data, prov;
    CellMap known, separate;
    bool matches(const State &s) const {
      return data == s.data && prov == s.prov && known.same(s.known) &&
             separate.same(s.separate);
    }
    void refresh(const State &s) {
      data = s.data; prov = s.prov; known = s.known; separate = s.separate;
    }
  };
  std::vector<PredicateCount> predicateCounts;
};

class Memory {
public:
  Memory(encode::Terms &t, const llvm::DataLayout &dl, bool trackInit = false);

  unsigned pointerBits() const { return ptrBits; }
  size_t objectCount() const { return objects.size(); }
  // Whether the walk has allocated a heap object on any path so far.
  bool anyHeap() const { return firstHeap < objects.size(); }
  // Induction can retract layout and table constraints, including rows
  // for prefix objects whose addresses were first used in the suffix.
  // An ordering range: base holds its start and past its end (place()).
  struct DeferredRange {
    encode::Term base, past, active;
    encode::Term origin, size;
    uint64_t align;
    bool observed;
  };
  using LayoutRange = DeferredRange;
  struct LayoutRun {
    struct Row { encode::Term active, base, past; };
    std::vector<Row> rows;
    encode::Term count, bases, pasts;
  };
  struct FreeOrderState {
    std::vector<std::shared_ptr<const LayoutRun>> runs;
    std::vector<LayoutRange> pending;
    std::vector<size_t> exposed;
    std::vector<DeferredRange> deferred;
    encode::Term chainOrder, chainEnd;
    size_t observedCount = 0;
    bool emitted = false;
    bool endpointDisjointness = false;
  };
  // Only outstanding marks retain the journal. Nested marks share its
  // append-only suffix, and rolling back consumes just that suffix.
  struct LayoutJournal {
    std::vector<uint64_t> bases, sizes, placed;
  };
  struct LayoutMark {
    encode::Term end, lowEnd, firstHigh, emptyHigh, bases, sizes;
    FreeOrderState freeOrder;
    bool orderInitialized = false;
    bool flexibleOrder = false;
    bool reserveLastPage = true;
    bool allBaseRows, allSizeRows;
    std::shared_ptr<LayoutJournal> journal;
    size_t objects, baseCount, sizeCount, placedCount;
  };
  LayoutMark markLayout() const;
  void rollbackLayout(LayoutMark mark);
  struct ObjectMark {
    size_t objects = 0;
    uint64_t reserved = FirstPage;
    bool endBounded = true;
    size_t codeAddresses = 0;
    uint64_t certainBytes = 0;
  };
  ObjectMark markObjects() const {
    return {objects.size(), reserved, endBounded, codeAddresses.size(), certainBytes};
  }
  void rollbackObjects(const ObjectMark &mark);
  const llvm::DataLayout &layout() const { return dl; }
  camada::SMTSortRef pointerSort();
  encode::Term null();
  encode::Term object(encode::Term p);
  encode::Term offset(encode::Term p);
  encode::Term ptr(encode::Term obj, encode::Term off);
  // p moved by delta bytes, a pointer-width bitvector.
  encode::Term advance(encode::Term p, encode::Term delta);
  // p with its address masked by m (llvm.ptrmask), keeping p's object.
  encode::Term mask(encode::Term p, encode::Term m);

  // Whether an allocator accepts an object of size bytes: at most
  // PTRDIFF_MAX, as glibc's malloc. It depends on the size alone, so the
  // solver cannot make a small allocation fail by placing earlier objects.
  encode::Term fits(encode::Term size);
  // Where an object lives, which says whether free may end its life.
  enum class Kind : uint8_t { Static, Stack, Heap, Code };
  // A new object of size bytes (pointer-width term) that exists when exists
  // holds; its layout constraints bind only then. Returns its start. An
  // address converted to a pointer may land in it only if exposed. Under
  // reuseFreed, a heap object may also go wherever it misses all live
  // objects once *freed records a freed heap object, as an allocator may hand
  // a freed block back, whole or in part (#753, #1677), unless the threaded
  // walker supplies a reuse predicate bound by the SC schedule.
  // freshStack keeps implicit argument storage in the ordinary placement
  // chain while still retaining its state for stack overlap checks.
  encode::Term allocate(encode::Term size, uint64_t align,
                              encode::Term exists, bool exposed = true,
                              Kind kind = Kind::Stack, State *freed = nullptr,
                              encode::Term scheduledReuse = {}, bool freshStack = false,
                              bool guaranteed = false);
  // Declared storage layout for memtrack roots; heap edges use the separate
  // tracked-block rule. Debug types preserve character storage after SROA.
  void setRootType(encode::Term p, llvm::Type *type,
                   const llvm::DIType *debugType = nullptr);
  // Pointer slots of an SSA value, including ABI-coerced aggregates. At a
  // call boundary, also recover address words in tagged integer registers.
  std::vector<encode::Term> valueRoots(encode::Term value, llvm::Type *type,
                                     const llvm::DIType *debugType = nullptr,
                                     bool addressWords = false);
  // Set where the program can see two objects share an address: it compares
  // pointers converted to integers, or carries one beyond integer arithmetic
  // (ir::load's keepAddressCompares).
  bool reuseFreed = false;
  // Arbitrary-state walks admitting captured callee locals also admit stack
  // address reuse. Identities remain fresh even when physical extents overlap
  // expired stack storage. allocate receives that path's lifetime state.
  bool reuseStack = false;
  // A replacement can be reached through a saved address only after an
  // exposed local ends, or from a captured generation in an arbitrary header.
  bool exposeReusedStack = false;
  bool stackMayHaveExpired() const { return expiredStack; }
  // The next allocate() makes an object whose address the program can observe
  // (relative order, or adjacency to another object's one-past address): the
  // walker's static over-approximation. Reset by allocate().
  bool observing = false;
  // Reserve the last page of the address space (for error pointers such as
  // ERR_PTR / MAP_FAILED). Set to false by the walker when the module cannot
  // observe the last page, keeping the gapped chain free of last-page bounds.
  bool reserveLastPage = true;
  // Some object made so far is observed.
  bool anyObserved = false;
  // Observed objects take any disjoint order and may meet at one past; set
  // at the first one placed. Other objects retain the gapped allocation chain.
  bool flexibleOrder = false;
  // Defer free-order disjointness until a solver query is UNSAT under the
  // retractable chain order. Disabled by default for direct unit tests.
  bool deferFreeOrder = false;
  // Arbitrary-header queries need order propagation through sorted runs.
  // Select the equivalent endpoint encoding before placing any ranges.
  void useEndpointDisjointness() {
    assert(!orderInitialized);
    freeOrder->endpointDisjointness = true;
  }
  // Allocates every global of m, and every function whose address is taken,
  // exposed as the predicate says; the globals' initialisers go in with
  // initialise().
  void allocateGlobals(const llvm::Module &m,
                       const std::function<bool(const llvm::GlobalValue *)> &exposed,
                       const std::function<bool(const llvm::GlobalValue *)> &observed = {});
  // The address of static object p never leaves the program: no pointer that
  // comes from outside it (EnvProvenance bytes, a bodyless call's result)
  // points into p. Only for an object that is not observed: another object's
  // one-past address may be the start of an observed one.
  void keepInside(encode::Term p) { kept.push_back(t.constant(object(p))->getZExtValue()); }
  // From now on such a pointer may (__VERIFIER_nondet_memory gives any bytes).
  void keepNothingInside() { kept.clear(); }
  // Where when holds, address a came from outside the program.
  void cameFromOutside(encode::Term a, encode::Term when);
  encode::Term global(const llvm::GlobalValue *g) const;
  void bindGlobal(const llvm::GlobalValue *g, encode::Term pointer) { globals[g] = pointer; }
  // g's object, or no term for a function whose address is not taken.
  encode::Term globalIfAny(const llvm::GlobalValue *g) const;
  // Recover a scalar from an existing model without flushing memory or
  // constructing a load. Each byte must already be present at the visit.
  std::optional<llvm::APInt> knownGlobal(
      const CellMap &known, const llvm::GlobalVariable &g,
      llvm::function_ref<const llvm::APInt *(encode::Term)> value) const;
  // Writes every global's initialiser into st; valueOf encodes constants
  // that are pointers into other globals.
  void initialise(State &st, const llvm::Module &m,
                  const std::function<encode::Term(const llvm::Constant *)> &valueOf);

  // The size in bytes of the object with id obj, a pointer-width term.
  encode::Term size(encode::Term obj);
  encode::Term address(encode::Term p);
  // Whether unsigned address order is exactly offset order for this pair.
  bool offsetsPreserveOrder(encode::Term p, encode::Term q);
  // Explicit pointer-to-integer conversions can reuse the bytes of a
  // mixed pointer load instead of reconstructing its numeric address.
  encode::Term integerAddress(encode::Term p);
  // Gives the address of a pointer whose value a later constraint fixes a
  // symbol of its own, made when the address is first asked for. Reading it
  // through the object would need the base of every object p may name.
  void deferPointerAddress(encode::Term p, std::string name) {
    pointerAddresses[p.id()] = {p, {}, std::move(name)};
  }
  bool pointerAddressRead(encode::Term p) const {
    auto it = pointerAddresses.find(p.id());
    return it != pointerAddresses.end() && it->second.address;
  }
  // The symbol, which the caller must constrain, or an empty term if nothing
  // asked for it: the address of p then goes through its object again.
  encode::Term settlePointerAddress(encode::Term p);
  // Whether p is a multiple of align (a power of two). Each object a choice
  // of pointers may point to is decided on its own: by the offset alone when
  // the object's alignment already is one, so no base address is needed; a
  // symbolic object's base would come from the bases array, which knows only
  // exposed objects.
  encode::Term aligned(encode::Term p, uint64_t align);
  // A call target may name data, a nonzero function offset or an invalid
  // object ID. Object 0 with a nonzero address remains possible external code.
  struct InvalidCode {
    encode::Term data, offset, invalid;
  };
  InvalidCode invalidCode(encode::Term p);
  // True when the current path proves an unsigned base distance >= bytes.
  bool separatedBy(encode::Term distance, encode::Term bytes);
  // p == q: object and offset equal, or, when one is outside the program,
  // the addresses: it may hold the address of an object allocated since it
  // was converted.
  encode::Term equal(encode::Term p, encode::Term q);
  // inttoptr: the exposed object that holds a, else object 0 at offset a
  // (null, or the memory outside the program). An a that can be in one
  // object only, its base plus an offset proved within it, gives an ordinary
  // pointer into it, not one made from an integer.
  encode::Term fromAddress(encode::Term a);
  // An inttoptr in the program: fromAddress, and outOfBounds then checks the
  // objects it may select, as one past an object decodes to it (#2259).
  encode::Term fromProgramAddress(encode::Term a);
  encode::Term convertAddress(encode::Term a); // fromAddress, before the maps
  // A concurrent walk can defer decoding until future allocations are known.
  std::function<encode::Term(encode::Term)> deferAddress;
  // Allocation visibility at the deferred conversion's event clock.
  std::function<encode::Term(uint64_t, encode::Term)> addressExists;
  // fromAddress of a fresh address from the environment, constrained to be
  // null or past the first page.
  encode::Term outsideAddress(encode::Term a);
  // to is from rewritten under the path's facts (Encoder::assuming): what
  // the first page's maps know of from holds of to where the two are equal.
  void rewritten(encode::Term from, encode::Term to);
  // A return address may be null or code, but cannot name a data byte.
  encode::Term fromCodeAddress(encode::Term a);
  // Bounds of the current path, supplied by the encoder. Saved address reads
  // recheck every answer before reuse; they never assume another path's facts.
  std::function<std::optional<encode::Terms::Bounds>(const encode::Term &)> known;

  // The encoder's current path decision for a store destination or allocation
  // guard, 1 or 0 when known and -1 otherwise. Never cached here.
  std::function<int(const encode::Term &)> decideCondition;

  // The guard of the code being walked: an access at ite(c, p, q) whose c
  // or not c it implies goes to one side only.
  encode::Term getContext() const { return context; }
  void setContext(encode::Term guard) { context = std::move(guard); }

  // Nondet contents: the environment's at the program's start, an
  // integer's for a pre-state left arbitrary.
  State initial(bool environment = true);
  void beginSCForwarding(State &st);
  void invalidateSCForwarding(State &st, encode::Term p);
  bool scForwarding(const State &st, encode::Term p);
  State ite(encode::Term c, const State &a, const State &b);
  // Multi-way merge of pairwise mutually exclusive (guard, state) arms whose
  // disjunction holds; groups matching cell and array values with Terms::choose.
  State merge(llvm::ArrayRef<std::pair<encode::Term, const State *>> arms);
  // Loads and stores of integers (i1 as a byte) and pointers.
  encode::Term load(State &st, encode::Term p, llvm::Type *ty);
  // Byte events carry the same data and pointer provenance as ordinary memory.
  std::vector<State::Cell> eventBytes(State &st, encode::Term p, uint64_t n);
  void eventBytes(State &st, encode::Term p, std::vector<State::Cell> bytes);
  // Whether later allocations leave this pointer load unchanged when
  // the slot itself is invariant.
  bool stablePointerSource(const State &st, encode::Term slot, encode::Term value,
                           encode::Term guard = {});
  void store(State &st, encode::Term p, encode::Term v, llvm::Type *ty, uint64_t owner = 0,
             bool mayBeAddress = false);
  // Whether a pointer or a stored address (see store) may be among the n bytes at p.
  bool mayHoldAddress(State st, encode::Term p, uint64_t n);
  // Gives new object p's bytes garbage provenance (when trackGarbage): nothing
  // wrote them yet. Other memory starts with the integer provenance.
  void markGarbage(State &st, encode::Term p);
  // Path-sensitive byte-level initialisation tracking (active when trackInit is true).
  void markUninitialised(State &st, encode::Term p);
  void markInitialised(State &st, encode::Term p);
  encode::Term isInitialised(State &st, encode::Term p, uint64_t n);
  // Whether each of the n bytes at p is initialised, and setting that: a
  // value only copied takes them from where it is loaded to where it is stored.
  std::vector<encode::Term> initBytes(State &st, encode::Term p, uint64_t n);
  void setInitBytes(State &st, encode::Term p, llvm::ArrayRef<encode::Term> init);
  // Writes byte to the n bytes at p. A fill of a whole object of at least
  // MinSeparate bytes is one constant array; a partial fill of at least
  // MinSeparate bytes in a known object is a lambda over the arrays below;
  // anything else goes byte by byte, which past MaxBytes is unsupported.
  void set(State &st, encode::Term p, encode::Term byte, uint64_t n);
  // Writes byte to every byte of the object p starts, whatever its size,
  // as one constant array: calloc with a size that is not constant.
  void fill(State &st, encode::Term p, encode::Term byte);
  void copy(State &st, encode::Term dst, encode::Term src, uint64_t n);
  // set and copy of len bytes, a pointer-width term with several values
  // (issue #292): the bytes below len change, the others keep theirs.
  // bound, if any, is a constant len does not exceed on the path. Below
  // MinSeparate, each byte up to it is an ite on len. Otherwise each array
  // that holds bytes of an object dst may point into becomes a lambda, as
  // for a partial fill or copy: an index is in the range where it is in
  // dst's object at a distance from dst below len. A copy reads its source
  // from the arrays as they were before, so the ranges may overlap.
  // Copies and fills can replace part of an integer element. Havoc needs
  // whole elements. Unsupported ranges, including field storage, fall back
  // to byte updates when a bound of at most MaxBytes is available.
  // A pending length check favors an exact length for element copies.
  // A source selects copy; without one this covers fill and havoc.
  bool canSkipLengthQuery(encode::Term dst, std::optional<uint64_t> bound,
                          encode::Term src = {}, bool checkLength = false);
  void set(State &st, encode::Term p, encode::Term byte, encode::Term len,
           std::optional<uint64_t> bound);
  void copy(State &st, encode::Term dst, encode::Term src, encode::Term len,
            std::optional<uint64_t> bound);
  // Gives the object of p, a pointer to a new object, arrays of its own
  // indexed by offset, before anything is written to it; with bits 16, 32
  // or 64, arrays of elements of that many bits.
  void own(State &st, encode::Term p, unsigned bits = 8);
  struct Field {
    uint64_t offset;
    unsigned bytes;
    bool pointer; // the field may carry pointer provenance, including through copies
  };
  // Disjoint fields of a non-exposed object, with power-of-two stride/widths;
  // the walker proves that accesses can be projected before calling this.
  void ownFields(State &st, encode::Term p, uint64_t stride,
                 const std::vector<Field> &fields);
  // Iteration n, a pointer-width term: whether it stored, and the value.
  using Iteration = std::function<std::pair<encode::Term, encode::Term>(
      const encode::Term &n)>;
  // The effect of a loop whose iterations n < count stored a value of type
  // ty at first + n * stride, as iteration(n) says, where first's object is
  // a constant and the stride at least the value's size.
  bool flatObject(encode::Term p) {
    const auto *id = t.constant(object(p));
    return id && !id->isZero() && !fieldStorage.count(id->getZExtValue());
  }
  // A field summary needs one column and no wrap of source byte offsets.
  bool canSummariseFields(encode::Term first, uint64_t stride, encode::Term count, unsigned bytes);
  // A seed included in the data formula keeps its original provenance.
  enum class ProvenanceWrites { Stored, PreserveFirst, All };
  // An identity store changes the provenance even when it leaves the data
  // intact. A sparse set of such stores supplies its own touch predicate.
  using Touched = std::function<encode::Term(const encode::Term &)>;
  void summarise(State &st, encode::Term first, uint64_t stride, llvm::Type *ty,
                 encode::Term count, Iteration iteration,
                 ProvenanceWrites provenance = ProvenanceWrites::Stored,
                 Touched touched = {}, bool address = false);
  // Install only the data of a proposed summary, or compare it at an
  // arbitrary offset. Never narrow provenance or initialization flags.
  bool prefixObject(State &st, encode::Term p, unsigned bytes);
  // The start of the array that holds the count elements of so many bytes at
  // first, first + stride, ..., or null if summarise cannot write them there.
  encode::Term prefixElements(State &st, encode::Term first, uint64_t stride, encode::Term count,
                              unsigned bytes);
  encode::Term prefixData(State &st, State &expected, encode::Term p,
                          encode::Term checkOffset = {});
  // Gives the n bytes at p nondet contents (__VERIFIER_nondet_memory), or
  // without n the whole object at p, as a call to a function without a body
  // may write any of it; for p into one of several objects, each where p
  // points into it. Without environment, the bytes are an integer's, as
  // the program's own scalar stores a loop summary stands for.
  void havoc(State &st, encode::Term p, std::optional<uint64_t> n = std::nullopt,
             bool environment = true);
  // The same for the len bytes at p, len a pointer-width term, as set
  // writes them (#760).
  void havoc(State &st, encode::Term p, encode::Term len, std::optional<uint64_t> bound,
             bool environment = true);
  // Fills len bytes at p, an array's start, with pointers the runtime wrote
  // (main's argv and envp): each null or past the first page.
  void runtimePointers(State &st, encode::Term p, encode::Term len);
  // Include all objects an address passed as an integer may name.
  void appendExposedObjects(llvm::SmallVectorImpl<encode::Term> &roots);
  // Guard-independent finite closure using the bodyless-call candidate and
  // stored-pointer rules. Havoc may redistribute any ID in the closure;
  // therefore subsequent calls cannot enlarge it without another pointer
  // store. The walker must exclude such stores and varying roots.
  llvm::SmallVector<encode::Term, 8> loopCallObjects(
      const State &st, llvm::ArrayRef<encode::Term> roots);
  void havocLoopCall(State &st, llvm::ArrayRef<encode::Term> objects);

  // Safety induction. Every byte can independently retain an earlier tag
  // or receive a pointer to any existing object (including private objects).
  // One summary tag per allocation site represents all older generations.
  // Resolve a loop-invariant address only within a single heap object.
  encode::Term heapRange(encode::Term base, uint64_t offset, uint64_t bytes);
  using HeaderRange = std::pair<encode::Term, uint64_t>;
  // An absent value denotes a fresh allocation or null. Its slot gets
  // arbitrary bytes and tags, including every historical generation.
  struct HeaderStore {
    encode::Term slot, value;
  };
  // Enumerate complete last writers of a concrete pointer slot. Refuse
  // partial overlaps and projected storage. Return indices so the caller
  // can distinguish fresh origins even for coincident destinations.
  bool possibleStores(encode::Term slot, llvm::ArrayRef<HeaderStore> stores,
                      llvm::SmallVectorImpl<unsigned> &indices);
  // Return false if a failed alias check required full havoc.
  bool havocHeader(State &st, llvm::ArrayRef<encode::Term> roots, bool unknown,
                   unsigned sites, bool releases, llvm::ArrayRef<encode::Term> slots = {},
                   llvm::ArrayRef<HeaderRange> ranges = {},
                   llvm::ArrayRef<HeaderStore> stores = {},
                   llvm::ArrayRef<encode::Term> callSources = {}, unsigned stackSites = 0);
  encode::Term headerPointer();
  // Forget summary contents before a bulk observation. Bytes and provenance
  // may describe any generation; concrete object contents remain intact.
  void havocHistory(State &st, llvm::ArrayRef<unsigned> partitions);
  bool hasHistory() const { return !history.empty(); }
  size_t historyCount() const { return history.size(); }
  encode::Term historical(encode::Term p);
  encode::Term historicalLeak();
  // The constant globals p may point into, each with where it does: a write
  // there modifies a string literal or an object defined const, which C11
  // leaves undefined (6.4.5p7, 6.7.3p6). A pointer made from an integer is
  // not counted, as it points into an object only by the addresses the
  // solver picks.
  std::vector<std::pair<const llvm::GlobalVariable *, encode::Term>>
  readOnly(encode::Term p);
  // What a call without a body writes, given the pointers it may write
  // through and those it only reads through: the whole object at each of
  // written, as havoc, but a constant global or a function, which the call
  // may not write. With reach, as such a call may follow the pointers
  // it finds (#114), also each object but a constant that a pointer stored
  // where any of them points may point to, transitively, where that pointer
  // points into an object that reaches it; a pointer made from an integer
  // (an address, or bytes nothing wrote) is not followed. Each object
  // written may then hold a pointer to any exposed object it got a pointer
  // into and to any object reached. An object reached is written only
  // where some object reached holds a pointer to it, and a written object
  // may point to it only there. Large selectors that exceed the projection
  // budget conservatively admit every candidate (#505).
  // Arbitrary headers need independent provenance choices for each byte:
  // different earlier calls may have retained different pointers.
  void havocCall(State &st, llvm::ArrayRef<encode::Term> written,
                 llvm::ArrayRef<encode::Term> read, bool reach,
                 bool independentProvenance = false);
  // Where free(p) is undefined in st (C17 7.22.3.3p2), by ESBMC's reasons:
  // p made from an integer, into an object not from the heap, not at the
  // start of its heap object, or into one the path already freed. All are
  // false where p is null or starts a live heap object.
  struct InvalidFree {
    encode::Term integer, nonHeap, offset, dead;
  };
  InvalidFree invalidFree(const State &st, encode::Term p);
  // Where p was read from bytes of a heap or stack object that nothing
  // wrote and is not null, or names no object in the first page, or is a
  // program-supplied address naming no object: dereferencing it is undefined.
  encode::Term garbage(encode::Term p);
  bool mayHoldGarbage(uint64_t o) const;
  // Whether bytes nothing wrote are told apart from an integer's, which
  // only the dereference checks use: each integer store over them then
  // stores its provenance too, which can double the solving time of a
  // program writing many integers to the heap or the stack.
  bool trackGarbage = false;
  // Whether every object lies in the lower half of the address space, as
  // those of a user program do on x86-64 and AArch64: no address of one is
  // negative as a signed integer. Set before the first object is placed.
  bool lowerHalf = false;
  // Where p points into a heap object the path freed (st.dead); false where
  // p is null, made from an integer, or into an object not from the heap.
  encode::Term freed(const State &st, encode::Term p);
  // Where some heap object that exists is not freed in st.
  encode::Term leaked(const State &st);
  // Where some live heap object is no longer tracked (valid-memtrack): no
  // pointer to it is held by a static object, another live heap object, a
  // local in stackRoots, or roots (the pointers in registers). A conditional
  // stack root is its pointer where live and null elsewhere. The
  // pointers pointers() finds over-approximate those memory holds, so this
  // under-approximates the objects lost: one held only by other lost objects
  // (a cycle, or a list behind a lost head) is not counted. False where
  // pointers() cannot tell what memory holds. A caller that conjoins the
  // result with its path guard passes it, so that the graph is simplified,
  // or proved rooted, under it as at a deferred exit.
  encode::Term untracked(const State &st, llvm::ArrayRef<encode::Term> roots,
                        llvm::ArrayRef<encode::Term> stackRoots,
                        encode::Term guard = {}, bool ends = true);
  // A union of mutually exclusive terminal states. Entries keep a closed
  // union and one open run of equal predicates over consecutive arrivals.
  // A singleton keeps its original guard instead of subtracting prefixes.
  // Prefix guards and run endpoints are copied with the graph at a checkpoint.
  struct LeakGraph {
    uint64_t arrivals = 0;
    encode::Term prefix;
    struct Entry {
      encode::Term finished, predicate, before, after, singleGuard;
      uint64_t last = 0;
    };
    llvm::DenseMap<uint64_t, Entry> live, rooted, lost;
    llvm::DenseMap<uint64_t, llvm::DenseMap<uint64_t, Entry>> from;
  };
  // Declared pointer locations for decoding roots from an SC snapshot.
  std::vector<encode::Term> rootSlots(encode::Term base, llvm::Type *fallback = nullptr);
  // ends says whether the program ends here. Only then must a word hold an
  // address in a block to refer to it: before, any byte that may come from
  // an address keeps the block, since the program can still compute it back.
  bool trackLeaks(LeakGraph &graph, encode::Term guard, const State &st,
                  llvm::ArrayRef<encode::Term> roots,
                  llvm::ArrayRef<encode::Term> stackRoots, bool ends = true);
  // Where some leak graph has an edge that memory may not hold: a leak it
  // shows is real, but its absence there proves nothing.
  encode::Term leakWordsMissed;
  // Includes the graph equations in the query, so replacing it at a deeper
  // bound leaves no old graph constraints in the incremental solver.
  // ExistsLeak is only for a positive query with fresh existential
  // auxiliaries. Its model need not label every unreachable node as such.
  enum class LeakQuery { ExactReachability, ExistsLeak };
  encode::Term untracked(const LeakGraph &graph, LeakQuery query = LeakQuery::ExactReachability);
  // Ends the life of the object p points into, as free(p) does.
  void free(State &st, encode::Term p);
  // Where p points into a local whose life ended (setLive); locals gets
  // the locals it may point into.
  encode::Term expired(const State &st, encode::Term p, std::vector<uint64_t> &locals);
  // Starts or ends the life of the local p points into (llvm.lifetime).
  void setLive(State &st, encode::Term p, bool live, bool stackLifetime = true);
  // Where an access of n bytes at p does not fit in the object p points
  // into: never object 0 (null, or memory outside the program), an unchecked
  // one, the exposed objects a pointer read from memory with no known
  // provenance might be in, or an object fromAddress made, unless p itself
  // came from fromProgramAddress: that may be one past its object. heap and scalar
  // say whether every object checked is from the heap, and is no array (on
  // the heap, an object of exactly n bytes when its size is constant).
  encode::Term outOfBounds(encode::Term p, uint64_t n, bool &heap, bool &scalar);
  // Where p points into an object outOfBounds checks.
  encode::Term checked(encode::Term p);
  // Where p is not null and the object it points into is unknown: outside the
  // program, a literal address, or garbage.
  encode::Term objectUnknown(encode::Term p);
  // Whether len bytes at p, a pointer-width term, lie in one live object. For
  // 0 bytes, p may be one past the object's end. It is false only where p is
  // null, garbage, or in an object whose extent and lifetime were examined, and
  // unknown elsewhere: memory from outside the program or of unknown size, a
  // function, an object p may reach only through an integer loaded from
  // memory, and one that setMayHaveEnded marked.
  encode::Term allocated(const State &st, encode::Term p, encode::Term len, encode::Term unknown);
  // Positive evidence for a witness-only read: p has tracked object
  // provenance, names an existing data object (live, where lifetimes are
  // tracked), and all n bytes fit.
  // Unlike outOfBounds, unknown and unchecked objects are not accepted.
  encode::Term readable(const State &st, encode::Term p, uint64_t n);
  // Marks the object p starts as a scalar, for outOfBounds.
  void setScalar(encode::Term p);
  // Marks the object p starts as one whose life may have ended unseen, for
  // allocated.
  void setMayHaveEnded(encode::Term p);
  // Marks the heap objects p may point into as held by the C library (an
  // open stream), which untracked never counts lost.
  void setLibraryHeld(encode::Term p);
  // The same ownership exemption for leak graphs assembled by the walker.
  bool isLibraryHeld(uint64_t object) const;
  // A pointer into the memory outside the program, for havoc.
  encode::Term outside() { return advance(null(), t.bv(1, ptrBits)); }
  // Whether p may point into object o, by the objects candidates() collects
  // for it: complete for an access at p, as prepare() relies on.
  bool mayPointInto(encode::Term p, uint64_t o) { return llvm::is_contained(candidates(p), o); }
  static constexpr uint64_t MaxBytes = 1 << 20;
  static constexpr uint64_t FirstPage = PageSize;
  static constexpr uint64_t MinSeparate = 1024;
  // Budget for projecting a stored pointer onto each target in havocCall.
  // A choice of constant object IDs shares its existing branch conditions,
  // so only its selector nodes and distinct IDs count.
  static constexpr unsigned MaxReachCondition = 16;

private:
  friend struct MemoryNullMemoTest;
  friend struct MemoryArrayMayBeTest;
  // A conversion's complete oracle read set. Matching answers replay the
  // same computation; allocation and rollback invalidate object metadata.
  struct AddressRead {
    encode::Term result;
    bool hasKnown = false;
    std::vector<std::pair<encode::Term, std::optional<encode::Terms::Bounds>>> bounds;
    std::vector<std::pair<encode::Term, int>> decisions;
    std::vector<std::pair<encode::Term, bool>> entails;
    std::vector<std::pair<encode::Term, encode::Term>> heapSelectors;
  };
  // Immutable store-chain facts, shared by reads at different indices. Base
  // exposure is fixed for an allocation; rollback clears these classifications.
  struct AddressTable {
    encode::Term array, below;
    std::vector<std::pair<encode::Term, encode::Term>> entries, choices, direct;
    std::optional<std::pair<uint64_t, uint64_t>> interval;
    bool distinct = false;
    bool foldable = false, allBases = true;
  };
  llvm::DenseMap<const void *, std::unique_ptr<AddressTable>> addressTables;
  const AddressTable &addressTable(encode::Term array);
  llvm::DenseMap<const void *, AddressRead> rootAddressReads;
  AddressRead *recordingAddress = nullptr;
  // Cache only complete leaf scans with no path-based range folds.
  // Keep the key alive and validate conditional owners on each hit.
  struct AddressScan {
    encode::Term address, result;
    std::vector<std::pair<unsigned, bool>> guards;
    bool program = false;
  };
  llvm::DenseMap<const void *, AddressScan> addressScans;
  bool programCast = false;
  int addressSide(const encode::Term &condition);
  bool addressEntails(const encode::Term &condition);
  // Set only during one typed-slot scan, whose context and facts stay fixed.
  llvm::DenseMap<const void *, encode::Term> *slotAddresses = nullptr;
  llvm::DenseMap<const void *, encode::Term> *slotHeapSelectors = nullptr;
  encode::Term fieldPointer(encode::Term p, unsigned bytes = 1);
  encode::Term fromAddress(encode::Term a, unsigned &budget,
                           llvm::DenseMap<const void *, encode::Term> &memo, bool splitTables = true);
  std::optional<uint64_t> directBase(encode::Term a, unsigned depth = 0) const;
  bool hasFoldableAddress(encode::Term a, unsigned &budget,
                          llvm::DenseSet<const void *> &seen) const;
  encode::Term bytePtr(encode::Term p, uint64_t i);
  void markPossiblyFreed(uint64_t id);
  void ensureLayout(uint64_t id);
  void pinBase(uint64_t id);
  void pinSize(uint64_t id);
  encode::Term base(encode::Term obj);
  bool matchingBases(encode::Term obj, encode::Term bits);
  encode::Term isNull(encode::Term p);
  // p as a load or store through it sees it: an access through null is
  // undefined (the dereference check reports it), so a choice with null
  // gives its other side, and what a store wrote a load reads back. A store
  // writing the null side's bytes of object 0 instead would make the memory
  // outside the program hold the pointers stored, and so point to every
  // object they may point to (#774).
  encode::Term nonNull(encode::Term p);
  encode::Term isNull(encode::Term p, llvm::DenseMap<const void *, encode::Term> &memo);
  encode::Term isNullMemo(encode::Term p, llvm::DenseMap<const void *, encode::Term> &memo);
  encode::Term alignedMemo(encode::Term p, uint64_t align,
                           llvm::DenseMap<const void *, encode::Term> &memo);
  bool hasPadding(llvm::Type *ty) const;
  using Key = std::pair<uint64_t, uint64_t>;
  std::optional<Key> key(encode::Term p) const;
  encode::Term ptr(const Key &k);
  // Moves the known bytes an access at p may alias into the arrays: those
  // of the objects p may point into.
  void prepare(State &st, encode::Term p);
  // The objects p may point into, through choices and explained array reads.
  // Follow provenance summaries through explained lambdas too, including
  // private IDs. An unexplained read includes object 0 and every exposed
  // object, or sets *read so the caller adds those.
  // Without integers, none for an object fromAddress made.
  struct ReadGroup;
  llvm::SmallVector<uint64_t, 4> candidates(encode::Term p, bool integers = true,
                                            bool *read = nullptr, ReadGroup *group = nullptr);
  // Build membership from sorted ids. For a complete selector we may
  // instead exclude a shorter complement, including integer arms.
  encode::Term matchesObjects(encode::Term p, llvm::ArrayRef<uint64_t> kept,
                              llvm::ArrayRef<uint64_t> complete = {});
  // havoc, with prov the provenance of the bytes of a whole object written;
  // a constant object is left as it is unless constants.
  void havocWith(State &st, encode::Term p, std::optional<uint64_t> n,
                 encode::Term prov, bool constants);
  // Where obj, an object id or a pointer, is object o, but by an address
  // converted to a pointer, unless integers.
  encode::Term into(encode::Term obj, uint64_t o, bool integers = false,
                    const llvm::DenseMap<const void *, encode::Term> *heapSelectors = nullptr);
  void havocObject(State &st, uint64_t o, encode::Term prov, bool header = false);
  // For each object of st that may hold a pointer, the objects other than
  // null it may point to, each with where it does: from its known bytes'
  // provenance and the stores in the arrays that hold its bytes. With
  // integers, a pointer made from an address points where its address is.
  // With exact, each condition is kept whole, however large, for the one
  // query untracked makes (havocCall gives up on large ones, #505).
  llvm::DenseMap<uint64_t, llvm::DenseMap<uint64_t, encode::Term>>
  pointers(const State &st, bool integers = false, bool exact = false,
           llvm::function_ref<bool(uint64_t)> includeSource = nullptr,
           llvm::DenseMap<uint64_t, uint64_t> *prefixes = nullptr);
  // Moves the known bytes of object into the arrays.
  void flush(State &st, uint64_t object);
  void flushObject(State &st, uint64_t object);
  // Evict objects in allocation order only until the known-byte cache fits.
  void trimKnown(State &st);
  struct ReadDispatch {
    encode::Term selector;
    uint64_t object;
    State::Cell arrays;
  };
  // Data-only reads may leave prov null; state updates and copies need both.
  // projected skips field routing for a private column or the source backing.
  State::Cell readByte(const State &st, encode::Term at, bool withProvenance = true,
                       bool projected = false, ReadDispatch *dispatch = nullptr);
  // Range writes define data and provenance independently. Only select
  // the column needed by a read of one of those definitions.
  enum class ReadPart { Data, Provenance, Both };
  // The byte at at from object's own arrays own, and those arrays with c
  // stored at at.
  State::Cell readOwn(uint64_t object, const State::Cell &own, encode::Term at,
                      ReadPart part);
  State::Cell storeOwn(uint64_t object, const State::Cell &own, encode::Term at,
                       const State::Cell &c);
  // The object of p when its elements are of type ty and p is at a symbolic
  // offset, where an access is one select or store once prepare(st, p) ran.
  std::optional<uint64_t> element(encode::Term p, llvm::Type *ty);
  // The arrays' bytes at a pointer that is not a known byte.
  State::Cell readArrays(const State &st, encode::Term at, ReadPart part = ReadPart::Both,
                         bool projected = false, ReadDispatch *dispatch = nullptr);
  // Give a known object not targeted by unresolved writes its own arrays.
  // Otherwise return the shared arrays. Existing partitions are retained,
  // including the offset-indexed arrays registered by own().
  State::Cell partition(State &st, uint64_t object);
  // Record candidate destinations before flushing any bytes for a write.
  // Existing partitions remain valid and still receive symbolic writes.
  void noteWrite(State &st, encode::Term p);
  // Monotone across paths and bounds: forgetting a candidate could create
  // partitions again after an unresolved write. This affects storage only.
  llvm::DenseSet<uint64_t> unresolvedWrites;
  void updateArrays(State &st, uint64_t object, const State::Cell &arrays);
  // Stores c at at in the arrays that hold object's bytes in st.
  void storeArrays(State &st, uint64_t object, encode::Term at, const State::Cell &c);
  CellMap mergeSeparate(encode::Term c, const State &a, const State &b);
  // Where object's own arrays index the pointer at: by offset for an object
  // given them by own(), divided by the element's bytes for one of
  // elements, by the whole pointer otherwise.
  encode::Term index(uint64_t object, encode::Term at);
  // A fill of the whole object at p, if p is one: true when done.
  bool fillObject(State &st, encode::Term p, encode::Term byte, uint64_t n);
  // An array-level copy of n bytes from src to dst, if handled without
  // byte-by-byte stores: true when done.
  bool copyArray(State &st, encode::Term dst, encode::Term src, uint64_t n,
                 bool backing = false);
  const char *copyRange(State &st, encode::Term dst, encode::Term src,
                        llvm::ArrayRef<uint64_t> sources, encode::Term len, uint64_t n = 0);
  void flushSources(State &st, llvm::ArrayRef<uint64_t> sources);
  // A partial-range lambda over the arrays below for n >= MinSeparate bytes
  // at p in constant object o. An empty valueAt requests fresh contents.
  bool applyRange(State &st, uint64_t o, encode::Term p, uint64_t n, const char *name,
                  std::function<encode::Term(const encode::Term &, const encode::Term &)> valueAt,
                  encode::Term prov = {});
  bool fillRange(State &st, encode::Term p, encode::Term byte, uint64_t n);
  bool fillElementRange(State &st, encode::Term p, encode::Term elem, uint64_t stride,
                        uint64_t count);
  bool havocRange(State &st, uint64_t o, encode::Term p, uint64_t n, encode::Term prov);
  void fill(State &st, uint64_t object, encode::Term byte);
  void setBytes(State &st, encode::Term p, encode::Term byte, uint64_t n);
  void writeKnownBytes(State &st, Key start, uint64_t n,
                       llvm::function_ref<State::Cell(uint64_t)> byte);
  // set for initialisers: no limit, as they were written byte by byte before.
  void fillOrSet(State &st, encode::Term p, encode::Term byte, uint64_t n) {
    if (!fillObject(st, p, byte, n) && !fillRange(st, p, byte, n))
      setBytes(st, p, byte, n);
  }
  void writeByte(State &st, encode::Term at, const State::Cell &c, bool projected = false);
  void writeSpan(State &st, encode::Term p, uint64_t n,
                 llvm::function_ref<State::Cell(uint64_t)> byte);
  void writeSymbolic(State &st, encode::Term p, uint64_t n,
                     llvm::function_ref<State::Cell(uint64_t)> byte, bool projected);
  encode::Term fieldRemainder(encode::Term off, uint64_t stride);
  struct StructStorage;
  const StructStorage *nonPowerFields(encode::Term p);
  void visitFields(const StructStorage &storage, encode::Term at,
                   llvm::function_ref<void(encode::Term, encode::Term)> visit);
  // The n bytes from p, and writing bytes there: with len, only those below
  // it, the others keeping their value.
  std::vector<State::Cell> readBytes(State &st, encode::Term p, uint64_t n);
  void writeBytes(State &st, encode::Term p, std::vector<State::Cell> bytes,
                  encode::Term len = {});
  void storeBytes(State &st, encode::Term p, encode::Term bits,
                  encode::Term prov);
  void storeConstant(State &st, encode::Term p, const llvm::Constant *c,
                     const std::function<encode::Term(const llvm::Constant *)> &valueOf);

  struct Object {
    encode::Term base, size, exists;
    uint64_t align;
    bool exposed;
    bool laidOut;
    Kind kind = Kind::Static;
    // The constant global or the function the object is, if either, which
    // the program may not write.
    const llvm::GlobalValue *constant = nullptr;
    // Not an array (a scalar or a struct), which names its bounds failure as
    // ESBMC does; and never bounds-checked: a global declared without a
    // size, or one of the library models' own (their tables).
    bool scalar = false, unchecked = false;
    // Kept by the C library (setLibraryHeld).
    bool libraryHeld = false;
    bool mayHaveEnded = false; // setMayHaveEnded
    // Monotone across paths and lifetime restarts. A speculative free
    // retained after rollback can only disable an address shortcut.
    bool possiblyFreed = false;
    // Monotone across paths and restarts, including non-reusing heaps.
    bool everDead = false;
    // A reused range can extend beyond the original request.
    encode::Term reused;
    // Stack lifetime snapshot at allocation. Deferred placements can be
    // observed in either order; the newer allocation decides overlap.
    encode::Term allocationDead;
    unsigned allocationDeadThrough = 0;
    llvm::Type *rootType = nullptr;
    const llvm::DIType *rootDebugType = nullptr;
    // Its order and adjacency are observable (observing).
    bool observed = false;
  };

  // The start of the last page objects may lie below.
  encode::Term lastPage();
  encode::Term belowLastPage(encode::Term base, encode::Term size);
  struct HeapRange {
    encode::Term base, past, exists, reuse;
    uint64_t id;
  };
  std::weak_ptr<std::vector<HeapRange>> delayedHeap;
  void deferHeapPairs(const Object &o, const State *life);
  void place(const Object &o, encode::Term past = {}, const State *lifetimes = nullptr);
  static void reserveRange(encode::Terms &t, unsigned ptrBits, FreeOrderState &st,
                           const DeferredRange &r);
  static void emitFreeOrder(encode::Terms &t, unsigned ptrBits, FreeOrderState &st);

  encode::Terms &t;
  camada::SMTSolver &s;
  const llvm::DataLayout &dl;
  unsigned ptrBits;
  std::vector<Object> objects;
  llvm::SmallVector<uint64_t, 8> kept; // keepInside
  // Sorted object IDs that are exposed (always starts with 0), maintained
  // incrementally so Memory::candidates can merge in O(|res| + |exposed|).
  std::vector<uint64_t> exposedObjects; // index = object id; 0 is null
  bool expiredStack = false;
  bool expiredExposedStack = false;
  std::vector<uint64_t> reusedObjects; // in allocation order, including deferred layouts
  size_t firstHeap = SIZE_MAX; // the lowest heap object id, for anyHeap
  llvm::DenseMap<const void *, uint64_t> baseToObj; // base symbol -> object id
  mutable std::weak_ptr<LayoutJournal> layoutJournal;
  llvm::DenseSet<uint64_t> baseRows; // rows published for symbolic decodes
  bool allBaseRows = false;        // an opaque ID can also name future objects
  llvm::DenseSet<uint64_t> sizeRows; // size rows published for symbolic size()
  bool allSizeRows = false;        // an opaque ID can also name future objects
  encode::Term bases;    // object id -> base address, created lazily on symbolic base()
  encode::Term sizes;    // object id -> size in bytes, created lazily on symbolic size()
  encode::Term end, lowEnd; // one past the last object in each range
  encode::Term firstHigh, emptyHigh; // first high ordinary base and whether absent
  // Immutable sorted runs index committed ranges; the buffer keeps local pairs.
  // Shared with Terms so deferred free-order release survives Memory reset before solving.
  std::shared_ptr<FreeOrderState> freeOrder = std::make_shared<FreeOrderState>();
  bool orderInitialized = false;
  uint64_t reserved = FirstPage; // upper bound on the space needed for a packed layout
  uint64_t certainBytes = 0; // room the objects allocate checks take
  bool endBounded = true;
  llvm::DenseMap<const llvm::GlobalValue *, encode::Term> globals;
  llvm::DenseMap<uint64_t, State::Cell> owned; // object id -> its initial arrays
  // Object id -> log2 of its element's bytes, for an object of elements.
  llvm::DenseMap<uint64_t, unsigned> shifts;
  struct FieldStorage {
    Field field;
    uint64_t object;
  };
  struct StructStorage {
    unsigned shift;
    uint64_t stride;
    std::vector<FieldStorage> fields;
  };
  llvm::DenseMap<uint64_t, StructStorage> fieldStorage;
  llvm::DenseMap<uint64_t, uint64_t> fieldOwners;
  // Virtual super-nodes used by non-exact pointers() to factor O(|readers| * |targets|)
  // edges into O(|readers| + |targets|) edges. Distinct from DenseMap empty/tombstone keys.
  static constexpr uint64_t ExposedSuperNode = UINT64_MAX - 2;
  static constexpr uint64_t HeaderSuperNodeMax = UINT64_MAX - 3;
  static constexpr uint64_t HeaderSuperNodeMin = UINT64_MAX - 65536;
  static bool isSuperNode(uint64_t id) {
    return id == ExposedSuperNode || (id >= HeaderSuperNodeMin && id <= HeaderSuperNodeMax);
  }
  // Provenance array source for a lambda provenance array: when fromObject is
  // set, only bytes belonging to *fromObject are read from array (indexed by
  // offset if byOffset, else by whole pointer); otherwise array is the same
  // object's own array below. With toObject, the pointers read are held by
  // that object, not by the objects of the indices they were stored at.
  struct ProvEdge {
    encode::Term array;
    std::optional<uint64_t> fromObject;
    bool byOffset;
    std::optional<uint64_t> toObject = std::nullopt;
    bool speculative = false; // may-edge only, never evidence of leak freedom
    encode::Term moved{};     // what a copy adds to the offset of each byte
  };
  llvm::SmallVector<ProvEdge, 2> copyEdges(const State &st, llvm::ArrayRef<uint64_t> sources,
                                           encode::Term moved);
  // The offsets in object o whose bytes in array may carry a provenance, or
  // false when only reading every offset would tell.
  bool provenanceOffsets(encode::Term array, uint64_t o,
                         llvm::SmallVectorImpl<encode::Term> &offsets);
  bool addressStored = false; // some store wrote AddressProvenance
  // Factored many-to-many copy provenance: every destination in dests (or the
  // enclosing separate object when dests is empty) may receive pointers from
  // any source in sources. Stored factored instead of as sources x dests edges.
  struct ProvCopy {
    llvm::SmallVector<ProvEdge, 2> sources;
    llvm::SmallVector<uint64_t, 4> dests;
    encode::Term to{}; // the object written, one of dests
  };
  // A lambda's provenance array (kept alive) -> the arrays it reads from,
  // which together hold every pointer it may hold.
  struct ProvEntry {
    encode::Term array;
    llvm::SmallVector<ProvEdge, 2> edges;
    llvm::SmallVector<ProvCopy, 1> copies;
    // Speculative may-edges to all non-field objects [0, allObjectsUpTo),
    // ignored by exact leak queries and factored via HeaderSuperNode otherwise.
    uint64_t allObjectsUpTo = 0;
  };
  llvm::DenseMap<const void *, ProvEntry> provBelow;
  ProvEntry &provenanceEdges(encode::Term array);
  // Provenance choices built by havocCall (kept alive) -> each target object
  // with its escape guard (where) and exact selector guard (where && pick==tag).
  // Non-exact reachability uses where so unconstrained selectors do not chain
  // across consecutive opaque calls, while exact leak queries keep the selector.
  struct HavocProvTarget {
    uint64_t object;
    encode::Term where, exact;
  };
  struct HavocProvEntry {
    encode::Term prov;
    llvm::SmallVector<HavocProvTarget, 4> targets;
  };
  llvm::DenseMap<const void *, HavocProvEntry> havocProv;
  // Compact headerTag(choice) terms (kept alive) -> object count limit, so
  // collectCandidates discovers all private/unexposed objects [0, limit).
  struct HeaderTagEntry {
    encode::Term tag;
    uint64_t limit;
  };
  llvm::DenseMap<const void *, HeaderTagEntry> headerTags;
  // One snapshot and per-source provenance summaries for return leak scans.
  // Trie differences invalidate only objects whose known bytes changed.
  CellMap leakKnown;
  llvm::DenseMap<uint64_t, std::vector<encode::Term>> leakKnownProvenance;
  llvm::DenseMap<uint64_t, bool> leakWhole; // wholePointers of leakKnown
  // Whether each pointer among o's known bytes is there as stored: a whole
  // aligned word into its target. The provenance alone then tells the edges.
  bool wholePointers(const State &st, uint64_t o);
  // Whether a byte of this provenance is known to belong to no heap address.
  bool offHeap(const encode::Term &prov) const;

  // Object ids whose existence implies death in this immutable array term.
  const llvm::BitVector &surelyDead(encode::Term dead);
  llvm::DenseMap<const void *, llvm::BitVector> surelyDeadSets;
  struct CandidateSet {
    llvm::SmallVector<uint64_t, 4> ids;
    bool fromMemory = false;
  };
  // Index-independent results, before expanding the current exposed set.
  static constexpr size_t CandidateCacheSize = 1u << 16;
  llvm::DenseMap<const void *, std::shared_ptr<const CandidateSet>> arrayCandidates[2];
  llvm::DenseMap<const void *, CandidateSet> pointerCandidates[2]; // indexed by integers
  llvm::DenseSet<const void *> candidateLeaves; // queried provBelow entries, including misses
  struct ReadGroup {
    llvm::SmallVector<encode::Term, 4> arrays;
    CandidateSet targets;
  };
  void collectCandidates(llvm::ArrayRef<encode::Term> roots, bool integers, bool arrayRoot,
                         CandidateSet &result, ReadGroup *group = nullptr);
  // Constant-index stores above an array's first unexplained write. The
  // immutable array is retained as the cache key; newer versions share the
  // persistent byte map of a cached prefix. Offset arrays use object zero.
  struct TableBytes {
    encode::Term array, fill;
    CellMap bytes;
  };
  llvm::DenseMap<const void *, TableBytes> tableByteCache;
  TableBytes tableBytes(encode::Term array);
  encode::Term readTable(const State &st, encode::Term p, llvm::Type *ty,
                         llvm::function_ref<encode::Term(const State::Cell &, encode::Term)> finish);
  enum class RangeWrite { Bytes, Havoc, Runtime };
  // The lambdas of set, copy and havoc with a symbolic len, byte d of the range
  // getting value(d, provenance too), whose pointers come from the arrays
  // from. Null when done, else why it cannot be, having changed nothing.
  // Only havoc and runtime initialization require aligned element ranges.
  const char *writeRange(State &st, encode::Term dst, encode::Term len, const char *name,
                         const std::function<State::Cell(const encode::Term &, bool)> &value,
                         llvm::ArrayRef<ProvEdge> from, RangeWrite mode = RangeWrite::Bytes);
  // Where len bytes at p lie in one of the live objects ids. Leaves in ids
  // those with a known extent.
  encode::Term within(const State &st, encode::Term p, encode::Term len,
                      llvm::SmallVectorImpl<uint64_t> &ids);
  // The objects of the pointers fromAddress made, kept alive.
  llvm::DenseMap<const void *, encode::Term> fromInteger;
  // Object selectors of fromProgramAddress results.
  llvm::DenseMap<const void *, encode::Term> programConverted;
  std::vector<encode::Term> codeAddresses;
  // Addresses available to the runtime's original argv and envp strings.
  encode::Term runtimeStarts;
  // Pointers whose null comparison simplifies without expanding fromAddress()
  // or reading bases: pointer (kept alive) -> equivalent (p == null()).
  llvm::DenseMap<const void *, std::pair<encode::Term, encode::Term>> nullEq;
  // Exact inverse of a completed address-range decode; keep both terms alive.
  llvm::DenseMap<const void *, std::pair<encode::Term, encode::Term>> decodedAddresses;
  struct PointerAddress { encode::Term pointer, address; std::string name; };
  llvm::DenseMap<const void *, PointerAddress> pointerAddresses;
  // The pointer each such symbol is the address of, for a load of its bytes.
  llvm::DenseMap<const void *, encode::Term> addressedPointers;
  // Like decodedAddresses, but only for explicit conversions. Stores and
  // pointer comparisons retain the ordinary object/offset expression.
  llvm::DenseMap<const void *, std::pair<encode::Term, encode::Term>> mixedAddresses;
  // The object of a pointer load made (kept alive) -> where it is garbage,
  // which load knows: comparing the object with the garbage id instead
  // makes the solver go through every provenance store before it.
  llvm::DenseMap<const void *, std::pair<encode::Term, encode::Term>> garbageOf;
  // Summary rows have no layout requirements. A concrete instruction
  // observing their identity requires a separate coverage obligation.
  llvm::SmallVector<uint64_t, 2> history;
  encode::Term headerTag(encode::Term choice);
  // Cached firstPage conditions for loaded and outside pointers.
  llvm::DenseMap<const void *, std::pair<encode::Term, encode::Term>> firstPageOf;
  // Where p is a nonnull address supplied by the program that names no
  // object, or an unmatched nonzero address in the first page. With
  // noObjectOnly, only the former.
  encode::Term firstPage(encode::Term p, bool noObjectOnly = false);
  // The no-object condition from address decoding, kept through arithmetic,
  // stores and rewrites. Addresses need not be literals.
  llvm::DenseMap<const void *, std::pair<encode::Term, encode::Term>> noObjectOf;
  bool hasNoObjectAddresses = false;
  encode::Term preserveNoObject(encode::Term p, encode::Term result);
  // Whether a provenance term may be v, through choices, stores and fills.
  bool mayBe(encode::Term prov, int64_t v);
  bool arrayMayBe(encode::Term array, int64_t v);
  // Whether a store may have written NoObjectProvenance (memory.cpp).
  bool noObjectStored = false;
  // Keyed by array terms, each kept alive beside its answer.
  llvm::DenseMap<std::pair<const void *, int64_t>, std::pair<encode::Term, bool>> arrayMayBeCache;
  unsigned fresh = 0;
  unsigned nextBase = 1;
  bool trackInit = false;
  encode::Term context;
  bool initialising = false;
  // Whether the context settles a condition, optionally using encoder facts
  // for byte stores and explicit integer-to-pointer casts.
  int side(const encode::Term &c, bool useFacts = false);
  void flushInitObject(State &st, uint64_t o);
  void flushInitFor(State &st, encode::Term p);
  encode::Term readInitByte(State &st, encode::Term p);
  void storeInitBytes(State &st, encode::Term p, uint64_t n,
                      llvm::function_ref<encode::Term(uint64_t)> byte);
  void writeInitBytes(State &st, encode::Term p, uint64_t n, encode::Term val);
  void writeInitRange(State &st, encode::Term p, uint64_t n, encode::Term val);
  void copyInitBytes(State &st, encode::Term dst, encode::Term src, uint64_t n);
  // The lambdas writeInitRange and copyInitBytes build past MaxBytes, for
  // len bytes, a pointer-width term.
  void initRange(State &st, encode::Term p, encode::Term len, encode::Term val,
                 encode::Term src = {});
  void copyInitRange(State &st, encode::Term dst, encode::Term src, encode::Term len);
  void markInitialisedObject(State &st, uint64_t o);
  encode::Term deadMatch(const State &, encode::Term, Kind, std::vector<uint64_t> *);
  std::optional<encode::Terms::Range> pathRange(encode::Term, bool reuse = false);
  encode::Term decisiveSize(encode::Term, uint64_t, llvm::ArrayRef<uint64_t>);
  // Whether len bytes at p's offset fit in p's object, which is one of kept.
  encode::Term accessFits(encode::Term p, encode::Term len, llvm::ArrayRef<uint64_t> kept);
  encode::Term deadAt(const State &st, uint64_t id);
  void mergeInit(encode::Term c, const State &a0, const State &b0, State &out);
};

} // namespace vereda::memory
