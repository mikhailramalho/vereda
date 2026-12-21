// Stage ir: recognize POSIX synchronization storage.
#pragma once

#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/BinaryFormat/Dwarf.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/Module.h>

namespace vereda::ir {
// An LLVM struct named for a C library type, as clang names a struct or union.
inline bool namedSyncType(const llvm::Type *ty, llvm::StringRef name) {
  auto *type = llvm::dyn_cast_if_present<llvm::StructType>(ty);
  return type && type->hasName() && (type->getName() == ("union." + name).str() ||
                                     type->getName() == ("struct." + name).str());
}

// Check the source typedef against the extent of the entire storage object.
inline bool syncTypedef(const llvm::DIType *type, llvm::StringRef typedefName,
                        llvm::TypeSize bits, bool allowWrapper = false) {
  using namespace llvm;
  bool found = false;
  SmallPtrSet<const DIType *, 8> seen;
  while (type && seen.insert(type).second) {
    if (auto *wrapper = dyn_cast<DICompositeType>(type)) {
      if (found) break;
      if (!allowWrapper) return false;
      if (wrapper->getTag() != dwarf::DW_TAG_structure_type ||
          wrapper->getElements().size() != 1)
        return false;
      auto *member = dyn_cast<DIDerivedType>(wrapper->getElements()[0]);
      if (!member || member->getTag() != dwarf::DW_TAG_member ||
          member->getOffsetInBits() || member->getSizeInBits() != type->getSizeInBits())
        return false;
      type = member->getBaseType();
      continue;
    }
    auto *derived = dyn_cast<DIDerivedType>(type);
    if (!derived) return false;
    switch (derived->getTag()) {
    case dwarf::DW_TAG_typedef:
      found |= derived->getName() == typedefName;
      break;
    case dwarf::DW_TAG_const_type:
    case dwarf::DW_TAG_volatile_type:
      break;
    default:
      return false;
    }
    type = derived->getBaseType();
  }
  return found && isa_and_nonnull<DICompositeType>(type) && type->getSizeInBits() == bits;
}

// A constant initializer can give a global an anonymous LLVM aggregate.
// Follow aliases, qualifiers and wrappers occupying one whole object.
inline bool globalMutex(const llvm::GlobalVariable &g,
                        llvm::StringRef typedefName = "pthread_mutex_t") {
  using namespace llvm;
  Type *storage = g.getValueType();
  // A sole field at offset zero occupies the same opaque object. Never
  // admit adjacent fields, whose ordinary accesses need separate ranges.
  while (auto *wrapper = dyn_cast<StructType>(storage)) {
    if (namedSyncType(wrapper, typedefName)) return true;
    if (wrapper->isOpaque() || wrapper->isPacked() || wrapper->getNumElements() != 1)
      break;
    storage = wrapper->getElementType(0);
  }
  if (!g.getValueType()->isStructTy()) return false;
  SmallVector<DIGlobalVariableExpression *, 1> vars;
  g.getDebugInfo(vars);
  if (vars.size() != 1 || vars.front()->getExpression()->getNumElements()) return false;
  const DIType *type = vars.front()->getVariable()->getType();
  return syncTypedef(type, typedefName, g.getParent()->getDataLayout().getTypeAllocSizeInBits(
      g.getValueType()), /*allowWrapper=*/true);
}

inline bool defaultMutex(const llvm::GlobalVariable &g) {
  return g.hasInitializer() && g.getInitializer()->isNullValue() &&
         !g.isConstant() && !g.isThreadLocal() && !g.isExternallyInitialized() && globalMutex(g);
}

} // namespace vereda::ir
