// Stage analysis: proves memory safety and cleanup for scalar code whose only
// objects are fixed entry allocas or local globals, with checked byte offsets.
#pragma once

namespace llvm { class Function; }

namespace vereda::analysis {
// False means unproved: the caller must use the ordinary walk. This proves
// only memory properties, irrespective of whether the program terminates.
bool provesMemorySafety(llvm::Function &entry);
} // namespace vereda::analysis
