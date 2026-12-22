// Stage walker: the trace, one step per source-level event in walk order.
// The witness stage reads it back under the solver's model.
#pragma once
#include "encode/terms.h"
#include "ir/debug.h"
#include <algorithm>
#include <cstdint>
#include <deque>
#include <llvm/ADT/Hashing.h>
#include <llvm/ADT/StringMap.h>
#include <llvm/ADT/StringRef.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace vereda::walker {

struct Step {
  // Call: the value a bodyless __VERIFIER_nondet_ function returned, for
  // the witness. Branch: a branch that decides a source condition (see
  // ir::branchSite) taken one way, for the witness.
  // ScalarSummary: an unreplayed scalar loop precedes the remaining trace.
  // Its guard says the loop executes, independently of its symbolic index.
  enum Kind : uint8_t { Assignment, Assumption, Check, Call, Branch, ScalarSummary, Blocked } kind;
  bool isUnsigned : 1 = false; // from the debug type; bitvectors carry no sign
  bool isFloat : 1 = false; // a half, float, double, x86 long double or fp128,
                        // printed from its bits
  bool isPointer : 1 = false; // an object id above an offset (Trace::pointerBits)
  bool isArtificial : 1 = false; // a variable the compiler made (a VLA's length):
                             // its value sizes a VLA's indices, but it is no state
  bool pointerLocal : 1 = false; // a whole SSA local whose debug updates can be followed
  // Interned indices into Trace's location and string tables: a long unrolled
  // loop repeats the same few source locations and variable names hundreds of
  // thousands of times.
  uint32_t loc = 0;
  uint32_t text = 0;
  uint32_t check = 0; // for Check, the index of the claim in the checks
  uint32_t frame = 0; // the invocation owning a pointer local; zero is unknown
  // Path condition at the step; for Check, the violation; for Branch, the
  // path condition with the branch taken.
  unsigned thread = 0;
  encode::Term guard;
  encode::Term value; // assignments and calls only
  // A store into a named variable kept in memory: the variable's debug type
  // and the byte offset written, from which the witness spells "a[2].x".
  const llvm::DIType *type = nullptr;
  encode::Term offset;
  // An assignment's own debug type, which says what a pointer points to.
  const llvm::DIType *valueType = nullptr;
  // A store into a local of constant size: that size in bytes, from which
  // the witness works out a VLA length the trace has no value for (#573).
  uint64_t size = 0;
  encode::Term clock;
};

// The source variable, global or function an object is, for naming a
// pointer into it: its name and debug type, and the function a local
// belongs to (empty for a global or a function).
struct ObjectName {
  std::string name;
  const llvm::DIType *type = nullptr;
  std::string function;
  bool isFunction = false;
};

// A contiguous trace fragment walked at a symbolic loop index. The witness
// selects a subsequence in iteration order, substituting the concrete index
// in each guard and returned value. Summaries cannot nest.
struct SummaryTrace {
  size_t begin, end;
  encode::Term index, trips, guard, lower;
};

class Trace {
public:
  // Race claims are keyed by both instructions. Each check's location
  // names one access and this table stores its peer even at the same site.
  std::unordered_map<unsigned, ir::SourceLoc> racePeers;

  // Clang can share a return at the closing brace among several explicit
  // returns. Preserve the guarded source edges into that common exit.
  struct ReturnEdge {
    encode::Term guard;
    ir::SourceLoc from;
  };
  std::unordered_map<uint32_t, std::vector<ReturnEdge>> returnEdges;

  uint32_t internLoc(const ir::SourceLoc &l) {
    auto [it, fresh] = locIds.try_emplace(l, static_cast<uint32_t>(locs.size()));
    if (fresh)
      locs.push_back(l);
    return it->second;
  }

  uint32_t internText(llvm::StringRef s) {
    auto [it, fresh] = textIds.try_emplace(s, static_cast<uint32_t>(texts.size()));
    if (fresh)
      texts.emplace_back(s);
    return it->second;
  }

  void add(Step::Kind kind, encode::Term guard, uint32_t locId, uint32_t textId,
           encode::Term value = {}, bool isUnsigned = false, unsigned check = 0,
           const llvm::DIType *type = nullptr, encode::Term offset = {}, bool isFloat = false,
           bool isPointer = false, bool isArtificial = false,
           const llvm::DIType *valueType = nullptr, uint64_t size = 0,
           uint32_t frame = 0, bool pointerLocal = false) {
    steps.push_back({kind, isUnsigned, isFloat, isPointer, isArtificial, pointerLocal,
                     locId, textId, check, frame, thread, guard, value, type, offset,
                     valueType, size});
    steps.back().clock = clock;
  }

  void add(Step::Kind kind, encode::Term guard, const ir::SourceLoc &loc, llvm::StringRef text,
           encode::Term value = {}, bool isUnsigned = false, unsigned check = 0,
           const llvm::DIType *type = nullptr, encode::Term offset = {}, bool isFloat = false,
           bool isPointer = false, bool isArtificial = false,
           const llvm::DIType *valueType = nullptr, uint64_t size = 0) {
    add(kind, guard, internLoc(loc), internText(text), value, isUnsigned, check, type, offset,
        isFloat, isPointer, isArtificial, valueType, size);
  }

  void nameObject(uint64_t object, ObjectName name) { names[object] = std::move(name); }
  const ObjectName *objectName(uint64_t object) const {
    auto it = names.find(object);
    return it == names.end() ? nullptr : &it->second;
  }
  // Object IDs retain their allocation kind even when no source name names them.
  void heapObjects(size_t from, size_t to) {
    if (heaps.size() < to)
      heaps.resize(to);
    for (size_t id = from; id < to; ++id)
      heaps[id] = true;
  }
  bool isHeapObject(uint64_t object) const {
    return object < heaps.size() && heaps[object];
  }
  // Unavailable bindings or uncertain heap lifetimes disable holder names.
  bool heapAliases = true;
  uint32_t nextInvocation() {
    // The trace outlives resumptions and never reuses a discarded suffix's IDs.
    return invocations == UINT32_MAX ? 0 : ++invocations;
  }
  // The width of a pointer's offset; its object id is the bits above.
  unsigned pointerBits = 64;
  unsigned thread = 0;
  encode::Term clock;

  const ir::SourceLoc &loc(const Step &s) const { return locs[s.loc]; }
  const std::string &text(const Step &s) const { return texts[s.text]; }

  auto begin() const { return steps.begin(); }
  auto end() const { return steps.end(); }
  size_t size() const { return steps.size(); }
  // An incremental walk retains both this trace and its Terms. Previously
  // observed roots are immutable, so visit just the suffix added since the
  // last bound. A checkpoint can replace that suffix even at the same size.
  void observeLayout(encode::Terms &terms) {
    while (observedSteps < steps.size() && terms.delayingLayout()) {
      const auto &step = steps[observedSteps++];
      for (auto term : {step.guard, step.value, step.offset})
        terms.observeLayout(term);
    }
    while (observedSummaries < summaries.size() && terms.delayingLayout()) {
      const auto &range = summaries[observedSummaries++];
      for (auto term : {range.guard, range.index, range.trips, range.lower})
        terms.observeLayout(term);
    }
  }

  void truncate(size_t n) {
    steps.resize(n);
    while (!summaries.empty() && summaries.back().end > n)
      summaries.pop_back();
    observedSteps = std::min(observedSteps, n);
    observedSummaries = std::min(observedSummaries, summaries.size());
  }
  void summarise(size_t begin, encode::Term index, encode::Term trips, encode::Term guard,
                 encode::Term lower = {}) {
    if (begin != size())
      summaries.push_back({begin, size(), index, trips, guard, lower});
  }
  const auto &summaryRanges() const { return summaries; }
  const Step &operator[](size_t i) const { return steps[i]; }
  void truncateObjects(size_t from, size_t to) {
    for (size_t id = from; id < to; ++id)
      names.erase(id);
    if (heaps.size() > from)
      heaps.resize(from);
  }
  bool empty() const { return steps.empty(); }
  // Drop the deduplication tables used only while adding steps.
  void releaseInternTables() {
    decltype(locIds)().swap(locIds);
    textIds = {};
  }

private:
  struct LocEq {
    bool operator()(const ir::SourceLoc &a, const ir::SourceLoc &b) const {
      return a.line == b.line && a.col == b.col && a.file == b.file && a.function == b.function;
    }
  };
  struct LocHash {
    size_t operator()(const ir::SourceLoc &l) const {
      return llvm::hash_combine(l.line, l.col, llvm::StringRef(l.file),
                                llvm::StringRef(l.function));
    }
  };

  size_t observedSteps = 0, observedSummaries = 0;
  std::deque<Step> steps;
  std::vector<SummaryTrace> summaries;
  std::vector<ir::SourceLoc> locs;
  std::unordered_map<ir::SourceLoc, uint32_t, LocHash, LocEq> locIds;
  std::vector<std::string> texts;
  llvm::StringMap<uint32_t> textIds;
  std::unordered_map<uint64_t, ObjectName> names;
  std::vector<bool> heaps;
  uint32_t invocations = 0;
};

} // namespace vereda::walker
