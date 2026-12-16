// Stage ir: recover calls with a complete x86-64 register contract.
#pragma once

namespace llvm {
class Module;
}

namespace vereda::ir {
void lowerAsmCalls(llvm::Module &m);
}
