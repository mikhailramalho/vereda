// Stage analysis: exhaustive concrete reachability for finite-input reactive
// loops.
#pragma once
#include <llvm/IR/Function.h>
#include <cstddef>
#include <optional>

namespace vereda::analysis {
// The return value is a proof, never a counterexample. An optional failure
// bound is only a hint for ordinary BMC to validate, not evidence of failure.
// Unsupported IR, nonconcrete state, unrestricted inputs and module runtime
// code provide neither result.
std::optional<size_t> explicitStates(
    llvm::Function &entry, std::optional<unsigned> *failureBound = nullptr);
} // namespace vereda::analysis
