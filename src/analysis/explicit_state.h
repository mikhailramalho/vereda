// Stage analysis: exhaustive concrete reachability for finite-input reactive
// loops.
#pragma once
#include <llvm/IR/Function.h>
#include <cstddef>
#include <optional>

namespace vereda::analysis {
// A result is a proof, never a counterexample. Unsupported IR, nonconcrete
// state, unrestricted inputs, module runtime code and reachable failures
// return no result.
std::optional<size_t> explicitStates(llvm::Function &entry);
} // namespace vereda::analysis
