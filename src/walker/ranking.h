// Stage walker: checks scalar linear rankings on one loop transition.
#pragma once
#include "walker/walker.h"
#include <llvm/ADT/STLFunctionalExtras.h>
#include <llvm/Analysis/LoopInfo.h>
namespace vereda::walker {
// Proves strict descent from an arbitrary loop header state, without a prefix.
// Refuses inner loops and bodies outside the total integer instruction subset.
bool ranking(llvm::Loop &loop, const Options &options, encode::Encoder &enc,
             memory::Memory &mem,
             llvm::function_ref<bool(encode::Term)> unsatisfiable);
}
