// Stage analysis: exclude error calls by finite closure of integer loop states.
#pragma once
#include <vector>

namespace llvm {
class Function;
}

namespace vereda::analysis {
struct Candidate;
// Proposals returned on failure require independent induction checks.
bool stateClosure(llvm::Function &entry, std::vector<Candidate> &proposals);
}
