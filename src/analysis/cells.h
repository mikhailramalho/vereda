// Stage analysis: the scalar cells of global objects, integers at a constant
// offset that only direct loads and stores can reach.
#pragma once

#include <cstdint>
#include <llvm/ADT/STLFunctionalExtras.h>
#include <llvm/ADT/SmallVector.h>
#include <vector>

namespace llvm {
class Constant;
class DominatorTree;
class Function;
class Instruction;
class Value;
class GlobalVariable;
class IntegerType;
class LoadInst;
class Module;
class StoreInst;
class Type;
}

namespace vereda::analysis {

// Whole-cell domains only track direct integer accesses. Stack slots must
// also be static, single-element allocations. Lifetime markers are allowed.
bool privateScalarCell(const llvm::Value &root);

struct ScalarCell {
  llvm::Value *root;
  int64_t offset;
  llvm::Type *type;
  llvm::SmallVector<llvm::StoreInst *> stores;
  llvm::SmallVector<llvm::LoadInst *> loads;
};

// The field-sensitive proof additionally requires a module-wide store
// audit, no inline assembly and no accesses from other functions. Clients
// still check initial values and whether loads can precede initialization.
void privateScalarCells(llvm::Function &f, llvm::DominatorTree &dt,
                        llvm::function_ref<bool(llvm::Instruction &)> total,
                        llvm::function_ref<void(ScalarCell)> visit);

// A whole integer global, a field of a structure or an array element. Its
// loads and stores are all those that read or write exactly this integer.
struct Cell {
  llvm::GlobalVariable *base;
  uint64_t offset; // in bytes
  llvm::IntegerType *type;
  llvm::Constant *initial; // undef if no initializer field has just this type
  llvm::SmallVector<llvm::LoadInst *, 4> loads;
  llvm::SmallVector<llvm::StoreInst *, 4> stores;
};

// Whether g is a plain program global eligible for private-cell tracking
// (definitive initializer, default address space, non-TLS, not internal model state).
bool isPrivateGlobalCandidate(const llvm::GlobalVariable &g);

// The cells the program reads that nothing but their own stores can change, in
// the order of the globals and then of the offsets.
std::vector<Cell> privateCells(llvm::Module &m);

// Read an exact initializer field. In particular, never fold padding or
// partly undefined bytes to a convenient tag or pointer.
llvm::Constant *initialField(llvm::GlobalVariable &global, uint64_t offset, llvm::Type *type);

} // namespace vereda::analysis
