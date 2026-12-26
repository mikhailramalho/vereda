// Stage analysis: facts of a loop header that hold on one side of a branch.
//
// A condition of the function that can be computed from the header's integer
// phis and values fixed before the loop splits the header's visits in two.
// Each side, and the header as a whole, keeps its own facts: linear equations
// modulo powers of two over the phis and the values they start from (which
// include remainders such as x % 2 == 0), the orders between the two operands
// of the function's comparisons, and the linear claims other producers made. A
// side starts with every fact, and each state seen on it drops or weakens
// those the state breaks. With c conditions, n phis and p comparisons that
// leaves at most (2c + 1)(2n + O(p)) facts.
//
// Only a fact that excludes a state the caller asks about becomes a claim.
// The caller searches for states that break a claim, on entry or an iteration
// after a state that satisfies them all, until none is left.
//
// These are proposals only (candidates.h).
#pragma once
#include "analysis/candidates.h"
#include <llvm/ADT/BitVector.h>
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/SetVector.h>
#include <tuple>

namespace vereda::analysis {

class BranchFacts {
public:
  // A comparison, or else a claim over the header's values.
  struct Fact {
    llvm::Value *test = nullptr;
    std::shared_ptr<const Candidate> linear = nullptr;
  };
  // The fact holds at every visit where guard, if any, has the value truth.
  struct Claim {
    llvm::Value *guard;
    bool truth;
    Fact fact;
  };
  explicit BranchFacts(const llvm::BasicBlock &header);
  // The program values claims read, each with the leaf that stands for it.
  const llvm::MapVector<const llvm::Value *, llvm::Value *> &inputs() const { return leaves; }
  // The private instructions claims are made of, operands first. Grows.
  llvm::ArrayRef<llvm::Instruction *> instructions() const { return storage->values; }

  // Keep linear proposals of other producers as facts too.
  void add(llvm::ArrayRef<Candidate> known);
  llvm::ArrayRef<Claim> claims() const { return chosen; }
  // Claim a fact that state breaks. False if none does but those already
  // claimed, which a solver that treats some operation as unknown may read
  // otherwise.
  bool exclude(const CandidateValues &state);
  // Make the facts, and with them the claims, true of a state. False if they
  // already were, or if a condition has no value there.
  bool admit(const CandidateValues &state);
  // Every fact still standing, a side's own only.
  std::vector<Claim> standing();
  std::vector<Candidate> candidates() const;

private:
  // The sum of coefficient times term equals constant, modulo 2^width.
  struct Row {
    std::vector<llvm::APInt> coefficients;
    llvm::APInt constant;
    std::shared_ptr<const Candidate> claim = nullptr;
  };
  struct Side {
    llvm::Value *guard = nullptr;
    bool truth = true;
    bool reached = false; // by a state its facts were made true of
    std::vector<Row> rows;
    llvm::BitVector facts;
  };
  // A header state with the values of the private instructions on it.
  struct State {
    CandidateValues inputs;
    llvm::DenseMap<const llvm::Value *, llvm::Constant *> values;
  };

  llvm::Value *copy(llvm::Value *root);
  llvm::Value *emit(llvm::Instruction *inst);
  std::shared_ptr<const Candidate> equation(const Row &row) const;
  State evaluate(const CandidateValues &state) const;
  bool refuted(const Fact &fact, const State &at) const;
  bool weaken(Side &side, const State &at);
  void reduce(std::vector<Row> &rows);
  // How many low bits all coefficients of a row that is not zero lack.
  unsigned commonShift(const Row &row) const;
  bool kept(const Claim &claim) const;
  llvm::APInt residual(const Row &row, const State &at) const;
  std::shared_ptr<WitnessExpression> expression(llvm::Value *result) const;
  Candidate candidate(const Claim &claim) const;

  const llvm::BasicBlock *header;
  std::shared_ptr<ProposalInstructions> storage = std::make_shared<ProposalInstructions>();
  llvm::MapVector<const llvm::Value *, llvm::Value *> leaves;
  llvm::DenseMap<llvm::Value *, llvm::Value *> copies;
  std::map<std::tuple<unsigned, unsigned, llvm::Type *, std::vector<llvm::Value *>>, llvm::Value *>
      numbered;
  // Leaves and private instructions that depend on a phi of the header.
  llvm::DenseSet<const llvm::Value *> carried;
  llvm::DenseSet<const llvm::BasicBlock *> above;
  // What equations are over: the header's integer phis and the values fixed
  // before the loop that they start from.
  llvm::SetVector<const llvm::Value *> terms;
  std::vector<Fact> facts;
  std::vector<Side> sides;
  std::vector<Claim> chosen;
  unsigned width = 1;
};

} // namespace vereda::analysis
