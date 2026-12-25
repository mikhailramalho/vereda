// Stage analysis: exclude error calls by finite closure of integer loop states.
#pragma once
#include <cstddef>
#include <utility>
#include <vector>

namespace llvm {
class BasicBlock;
class CallInst;
class ConstantInt;
class Function;
class Instruction;
}

namespace vereda::analysis {
struct Candidate;
// Space for explicit states or symbolic predecessors.
inline constexpr size_t MaxSavedFacts = 500000;
// A possible error path. Only a fresh walk from entry can confirm it.
struct ClosurePath {
  unsigned visits = 0;
  std::vector<std::pair<llvm::CallInst *, llvm::ConstantInt *>> inputs;
  std::vector<std::pair<llvm::Instruction *, llvm::BasicBlock *>> edges;
};
// Proposals returned on failure require independent induction checks.
bool stateClosure(llvm::Function &entry, std::vector<Candidate> &proposals, ClosurePath &path);
}
