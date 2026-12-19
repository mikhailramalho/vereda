// Stage analysis: exclude error calls by finite closure of integer loop states.
#pragma once

namespace llvm {
class Function;
}

namespace vereda::analysis {
bool stateClosure(llvm::Function &entry);
}
