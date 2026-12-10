// Stage walker: checks scalar linear rankings on one loop transition.
#pragma once
#include "walker/walker.h"
#include <llvm/ADT/STLFunctionalExtras.h>
#include <llvm/Analysis/LoopInfo.h>
namespace vereda::walker {
// Proves strict descent from an arbitrary loop header state, without a prefix.
// Refuses inner loops and bodies outside the total integer instruction subset.
// unsatisfiable answers one query; for a satisfiable one it fills values with
// its model's value of each term of watch, or leaves it empty if one is unknown.
bool ranking(llvm::Loop &loop, const Options &options, encode::Encoder &enc,
             memory::Memory &mem,
             llvm::function_ref<bool(encode::Term bad, llvm::ArrayRef<encode::Term> watch,
                                     std::vector<llvm::APInt> &values)> unsatisfiable);
}
