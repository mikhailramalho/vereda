// Stage analysis: loop-header invariant candidates, the one interface between
// whatever proposes an invariant (intervals.h, recurrences.h,
// affine.h, octagons.h, and local global-cell affine proposals) and the
// k-induction step that uses it (walker::Options::candidates). A candidate is
// a claim, never a fact: the step checks it where the loop is entered and one
// iteration after its havoc, and drops one that either check refutes, so a
// producer that is imprecise or wrong costs precision or time, never a wrong
// verdict (docs/survey/2026-12-07-interval-candidates.md).
#pragma once
#include <llvm/ADT/MapVector.h>
#include <llvm/ADT/DenseSet.h>
#include <llvm/ADT/APInt.h>
#include <llvm/ADT/SmallVector.h>
#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/ConstantRange.h>
#include <llvm/IR/Value.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/ModuleSlotTracker.h>
#include <llvm/Support/raw_ostream.h>
#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace llvm { class GlobalVariable; class Loop; }

namespace vereda::analysis {

// A load used as a fixed cell descriptor reads the arrival snapshot,
// never the SSA result of executing that instruction.
const llvm::LoadInst *candidateCell(const llvm::Value *value);

inline uint64_t nextCandidateId() {
  static std::atomic<uint64_t> next{1};
  return next.fetch_add(1, std::memory_order_relaxed);
}

// A scalar expression from the program or a witness module. Leaves refer to the verified
// program. Evaluate in dependency order, checking reads in the arrival memory.
struct ProposalInstructions {
  std::vector<llvm::Instruction *> values;
  std::vector<std::shared_ptr<llvm::Argument>> inputs;
  ~ProposalInstructions() {
    for (auto *i : values) i->dropAllReferences();
    for (auto *i : values) i->deleteValue();
  }
};

struct WitnessExpression {
  // Own detached instructions synthesized by bounded proposal producers.
  std::shared_ptr<ProposalInstructions> ownedInstructions;
  std::string origin;
  llvm::Value *result;
  bool negate = false;
  bool productRecurrence = false;
  llvm::Value *guard = nullptr;
  bool guardValue = true;
  std::vector<std::pair<llvm::Value *, const llvm::Value *>> inputs;
  std::vector<std::pair<llvm::Value *, const llvm::GlobalVariable *>> addresses;
  std::vector<llvm::Instruction *> instructions;
  // Optimisation may express a source scalar as a pure header DAG (for
  // example truncating a widened phi). Evaluate it from this arrival's phis.
  std::vector<const llvm::Value *> headerInputs;
  std::vector<llvm::Instruction *> headerInstructions;
};

// At every visit of header, the sum of coefficient times value over terms,
// wrapping at their one integer width, optionally reduced by an unsigned
// remainder, lies in one of allowed when the optional comparison holds:
// a range, a finite set, or one affine/remainder equality.
struct Candidate {
  const llvm::BasicBlock *header;
  // A value is a phi of header, a scalar global or static alloca (what it
  // holds at the header), a fixed cell marked in memoryTerms, or an
  // immutable integer such as a constant, argument or instruction that strictly
  // dominates header. The step ignores a candidate with any other value.
  // Operand widths match the sum unless zeroExtendTerms is set.
  std::vector<std::pair<const llvm::Value *, llvm::APInt>> terms;
  llvm::SmallVector<llvm::ConstantRange, 1> allowed;
  // When present, take the unsigned remainder of the wrapping linear sum
  // before testing allowed. The modulus has the sum's width and is nonzero.
  std::optional<llvm::APInt> modulus = std::nullopt;
  // When present, claim the range only if the signed comparison holds.
  // Both values must be header phis or loop-invariant integers available there.
  std::optional<std::pair<const llvm::Value *, const llvm::Value *>> ifSignedLE = std::nullopt;
  // When present, claim anything above or below only where this expression of
  // the header's values holds.
  std::shared_ptr<const WitnessExpression> condition = nullptr;
  // Stable identity across candidate list edits, used to key retained claims.
  // Builders that copy and change a proposal must give the result a fresh id.
  // Copies of the same claim between step lists preserve this identity.
  uint64_t id = nextCandidateId();

  // Both operands are positive and their mathematical product fits a signed
  // integer of their width. This is independent of the affine representation.
  std::optional<std::pair<const llvm::Value *, const llvm::Value *>> positiveProduct = std::nullopt;

  // A separate pointwise claim over the entry snapshot, instantiated and
  // checked locally by each step that uses this store.
  const llvm::Value *prefixStore = nullptr;
  // A consumer can suggest a property of each element. Keep it separate
  // from allowed, which constrains a scalar sum at a base visit.
  struct ElementGoal {
    std::optional<llvm::ConstantRange> range;
    bool equalsIndex = false;
    bool multipleWriters = false;
    bool includeSeed = false;
    bool operator==(const ElementGoal &) const = default;
  };
  std::shared_ptr<const ElementGoal> elementGoal;
  // A later comparison of an array element, claimed at this header for the
  // elements up to the one this loop reads next: what it learns by reading.
  // prefixStore is then the comparison. The claim is evaluated as the later
  // code would, with the values the loop leaves behind taken at this header.
  // The address of read is a recurrence of the loop. What it reads in
  // iteration j, the later code reads in iteration j + shift of the loop at
  // later, or, without one, when index is j + shift. The claim starts where
  // the later code does, at zero.
  struct ReadGoal {
    const llvm::LoadInst *read, *element;
    const llvm::BasicBlock *later;
    const llvm::Value *index;
    int64_t shift;
    unsigned side; // the comparison's operand that is the element
    llvm::CmpInst::Predicate predicate;
    // What leaves the loop on its back edge, and the phi that receives it.
    std::vector<std::pair<const llvm::Value *, const llvm::PHINode *>> updates;
    std::vector<llvm::Instruction *> instructions; // operands first
    std::vector<std::pair<const llvm::Value *, bool>> guards;
    bool operator==(const ReadGoal &) const = default;
  };
  std::shared_ptr<const ReadGoal> readGoal;
  // With prefixStore, propose a scalar equal to the modular sum, over the
  // initialized prefix indexed by predicateIndex, of what the later loop
  // that accumulates predicateFold adds for each element.
  const llvm::PHINode *predicateCounter = nullptr;
  const llvm::PHINode *predicateIndex = nullptr;
  const llvm::PHINode *predicateFold = nullptr;

  std::shared_ptr<const WitnessExpression> witness = nullptr;

  // A pointer phi or a pointer loaded from a fixed static slot belongs
  // to this set of addresses. No membership is assumed without proof.
  const llvm::Value *pointer = nullptr;
  std::shared_ptr<const std::vector<const llvm::Value *>> addresses;

  // For a fixed cell we can also propose only the object identity. Even
  // if an alias changes the offset, the provenance may still be preserved.
  bool objectsOnly = false;

  // Zero-extend each integer operand to the coefficient width before the
  // wrapping sum. Ordinary candidates continue to require identical widths.
  bool zeroExtendTerms = false;

  // Terms explicitly interpreted as fixed memory cells rather than SSA
  // results. Other producers may use a dominating load as a fixed SSA input.
  std::vector<const llvm::Value *> memoryTerms;

  const llvm::LoadInst *cell(const llvm::Value *value) const {
    for (const auto *term : memoryTerms)
      if (term == value)
        return candidateCell(value);
    return nullptr;
  }

  bool operator==(const Candidate &other) const {
    return header == other.header && witness == other.witness &&
           condition == other.condition &&
           memoryTerms == other.memoryTerms &&
           zeroExtendTerms == other.zeroExtendTerms &&
           objectsOnly == other.objectsOnly &&
           pointer == other.pointer && (!pointer || *addresses == *other.addresses) &&
           (elementGoal == other.elementGoal ||
            (elementGoal && other.elementGoal && *elementGoal == *other.elementGoal)) &&
           (readGoal == other.readGoal ||
            (readGoal && other.readGoal && *readGoal == *other.readGoal)) &&
           prefixStore == other.prefixStore && predicateCounter == other.predicateCounter &&
           predicateIndex == other.predicateIndex &&
           predicateFold == other.predicateFold && terms == other.terms &&
           allowed == other.allowed && positiveProduct == other.positiveProduct &&
           modulus == other.modulus && ifSignedLE == other.ifSignedLE;
  }

  // "2*%i + -1*%j in [-5,-4)", ranges as half-open [lower,upper), wrapping
  // where upper is below lower.
  std::string describe() const {
    llvm::ModuleSlotTracker slots(header->getModule(), false);
    return describe(slots);
  }

  // Reuse numbering across a batch while the module remains unchanged.
  std::string describe(llvm::ModuleSlotTracker &slots) const {
    slots.incorporateFunction(*header->getParent());
    std::string out;
    llvm::raw_string_ostream os(out);
    if (condition)
      os << (condition->negate ? "if not (" : "if (") << condition->origin << ") then ";
    if (witness) {
      if (witness->origin.empty()) {
        if (witness->guard) {
          os << (witness->guardValue ? "if " : "if !");
          witness->guard->printAsOperand(os, false, slots);
          os << " then ";
        }
        if (witness->negate)
          os << "!";
        witness->result->printAsOperand(os, false, slots);
        os << " at ";
      } else
        os << "witness " << witness->origin << " at ";
      header->printAsOperand(os, false, slots);
      return out;
    }
    if (pointer) {
      pointer->printAsOperand(os, false, slots);
      os << (objectsOnly ? " in pointer object set" : " in pointer set");
      for (auto *v : *addresses) {
        os << " ";
        v->printAsOperand(os, false, slots);
      }
      return out;
    }
    if (readGoal) {
      os << (readGoal->guards.empty() ? "" : "guarded ") << "read prefix ";
      readGoal->element->printAsOperand(os, false, slots);
      os << " " << llvm::CmpInst::getPredicateName(readGoal->predicate) << " ";
      llvm::cast<llvm::CmpInst>(prefixStore)->getOperand(1 - readGoal->side)
          ->printAsOperand(os, false, slots);
      os << " for ";
      readGoal->read->printAsOperand(os, false, slots);
      os << " at ";
      header->printAsOperand(os, false, slots);
      return out;
    }
    if (prefixStore) {
      os << (predicateCounter ? "ghost predicate count at " : "written prefix at ");
      header->printAsOperand(os, false, slots);
      return out;
    }
    if (positiveProduct) {
      os << "positive signed product in range (";
      positiveProduct->first->printAsOperand(os, false, slots);
      os << ", ";
      positiveProduct->second->printAsOperand(os, false, slots);
      os << ")";
      return out;
    }
    if (ifSignedLE) {
      os << "if ";
      ifSignedLE->first->printAsOperand(os, false, slots);
      os << " <=s ";
      ifSignedLE->second->printAsOperand(os, false, slots);
      os << " then ";
    }
    for (const auto &[value, coefficient] : terms) {
      if (&value != &terms.front().first)
        os << " + ";
      if (!coefficient.isOne()) {
        coefficient.print(os, true);
        os << "*";
      }
      if (auto *load = cell(value)) {
        os << "cell(" << *load->getType() << ", ";
        load->getPointerOperand()->printAsOperand(os, false, slots);
        os << ")";
      } else
        value->printAsOperand(os, false, slots);
    }
    if (modulus) {
      os << " urem ";
      modulus->print(os, false);
    }
    os << " in ";
    for (const llvm::ConstantRange &r : allowed)
      os << (&r == &allowed.front() ? "" : " or ") << r;
    return out;
  }
};

// Propose left + gap <= right in unsigned mathematical order.
// The operands have the same integer width and the gap fits that width.
Candidate unsignedLE(const llvm::BasicBlock *header, const llvm::Value *left,
                     const llvm::Value *right, const llvm::APInt &gap = llvm::APInt(1, 0));

// Unsigned hulls of the base walk's header observations, in visit order.
// These supply proposals only. Even a singleton needs both step obligations.
struct HeaderDifference {
  const llvm::Value *left;
  const llvm::Value *right;
  llvm::SmallVector<llvm::ConstantRange, 2> allowed;
  // Endpoint pairs of widths up to 32 fit in one word. Preserve visit order
  // without retaining two APInts per concrete observation.
  llvm::SmallVector<uint64_t, 2> compactAllowed;
  unsigned width = 0;
  bool empty() const { return allowed.empty() && compactAllowed.empty(); }
  bool uninformative() const {
    if (empty()) return true;
    for (const auto &range : allowed)
      if (range.isFullSet() || range.isEmptySet()) return true;
    for (uint64_t pair : compactAllowed)
      if (uint32_t(pair) == uint32_t(pair >> 32)) return true;
    return false;
  }
  void append(const llvm::ConstantRange &range) {
    assert(!width || width == range.getBitWidth());
    width = range.getBitWidth();
    if (width <= 32)
      compactAllowed.push_back(range.getLower().getZExtValue() |
                               (range.getUpper().getZExtValue() << 32));
    else
      allowed.push_back(range);
  }
  template <class F> void forEach(F &&f) const {
    for (const auto &range : allowed) f(range);
    for (uint64_t pair : compactAllowed)
      f(llvm::ConstantRange(llvm::APInt(width, uint32_t(pair)),
                            llvm::APInt(width, pair >> 32)));
  }
  // Membership is separate so witness proposals keep their observation order.
  llvm::DenseSet<std::pair<llvm::APInt, llvm::APInt>> observed;
  // Small singleton observations need one machine word, not two APInts.
  // The high word encodes the width; neither DenseSet sentinel can occur.
  llvm::DenseSet<uint64_t> singletons;
};
struct HeaderRanges : llvm::MapVector<const llvm::Value *, llvm::ConstantRange> {
  // Keep separate arrival ranges: joining the initializer with a backedge
  // can erase a useful disjunction. These remain unchecked proposals.
  std::vector<HeaderDifference> differences;
};
using WitnessRanges = llvm::MapVector<const llvm::BasicBlock *, HeaderRanges>;

// The marked module must outlive the candidates.
// Return a diagnostic if the claim cannot be imported.
std::string witnessCandidate(llvm::Module &program, llvm::Module &marked,
                             llvm::StringRef origin, std::vector<Candidate> &out);

// Exact values observed together at a reachable header visit.
using CandidateValues = std::map<const llvm::Value *, llvm::APInt>;
// A concrete counterexample to a candidate, not an invariant assumption.
// Missing operands or unsupported guards leave the proposal unchecked.
bool refutedByValues(const Candidate &candidate, const CandidateValues &values);

// Normalized loop branch guard: tested <pred> limit holds while staying in
// loop (or as the comparison's own predicate when both successors stay inside).
struct LoopGuard {
  llvm::Value *tested;
  llvm::Value *limit;
  llvm::ICmpInst::Predicate pred;
  bool exits;
};

std::optional<LoopGuard> normalizeLoopGuard(const llvm::Loop &loop,
                                            const llvm::BasicBlock *block);

// Under unreach-call the walker checks reach_error before entering its body.
// Multi-property execution continues past ordinary assertion failures.
struct CandidateCallOptions {
  bool unreachCall = false;
  bool multiProperty = false;
  // Propose global ranges assuming opaque effects are irrelevant. Never
  // used by the walker, which must validate each proposal after havoc.
  bool proposePreserved = false;
};

// Propose candidates in the entry function and its reachable direct callees.
// The walker separately audits whether their loop shape admits induction.
// additionalRecurrences returns global-cell relations, further equalities and
// recurrences for a retry after the ordinary candidates leave a step inconclusive.
std::vector<Candidate> reachableCandidates(llvm::Function &entry,
                                           bool additionalRecurrences = false,
                                           bool quotientProducts = false,
                                           CandidateCallOptions calls = {});

// Comparison ranges at a selected inner header, including counters whose
// conditional updates are not affine recurrences. Every proposal is checked.
std::vector<Candidate> comparisonCandidates(const llvm::BasicBlock &header);

// Affine comparisons and unit-increment exit proposals, translated through
// nested carried phis to this header and its enclosing headers. Every
// relation remains a checked claim.
std::vector<Candidate> relationalCandidates(const llvm::BasicBlock &header);

} // namespace vereda::analysis
