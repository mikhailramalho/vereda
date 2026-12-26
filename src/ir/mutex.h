// Stage ir: recognize POSIX synchronization storage.
#pragma once

#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/BinaryFormat/Dwarf.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/Module.h>

namespace vereda::ir {
// C11's name for a POSIX type whose calls stand for its own, else empty.
inline llvm::StringRef c11SyncName(llvm::StringRef name) {
  return name == "pthread_mutex_t" ? "mtx_t" : name == "pthread_cond_t" ? "cnd_t" : "";
}

// Strip clang's "union." or "struct." LLVM record prefix, returning true on match.
inline bool stripRecordPrefix(llvm::StringRef &name) {
  return name.consume_front("union.") || name.consume_front("struct.");
}

// llvm-link disambiguates colliding record names with a decimal suffix.
// Strip only complete suffixes. An unrelated record sharing the base
// spelling is not a library synchronization object.
inline llvm::StringRef syncRecordName(const llvm::Type *ty) {
  auto *type = llvm::dyn_cast_if_present<llvm::StructType>(ty);
  if (!type || !type->hasName())
    return {};
  auto own = type->getName();
  if (!stripRecordPrefix(own))
    return {};
  while (own.contains('.')) {
    auto [base, suffix] = own.rsplit('.');
    if (suffix.empty() || suffix.find_first_not_of("0123456789") != llvm::StringRef::npos)
      return {};
    own = base;
  }
  return own;
}

inline bool namedSyncType(const llvm::Type *ty, llvm::StringRef name) {
  auto own = syncRecordName(ty);
  return !own.empty() && (own == name || own == c11SyncName(name));
}

// C11 has no static initializer for these: zero bytes are no valid object, and
// a use needs mtx_init or cnd_init first.
inline bool c11SyncType(const llvm::Type *ty) {
  auto own = syncRecordName(ty);
  return own == "mtx_t" || own == "cnd_t";
}

// Whether the program called mtx_* or cnd_*, whose objects may be anywhere.
inline bool usesC11Sync(const llvm::Module &m) { return m.getNamedMetadata("vereda.c11.sync"); }

// Check the source typedef against the extent of the entire storage object.
inline bool syncTypedef(const llvm::DIType *type, llvm::StringRef typedefName,
                        llvm::TypeSize bits, bool allowWrapper = false,
                        bool allowC11 = false) {
  using namespace llvm;
  bool found = false;
  StringRef c11 = allowC11 ? c11SyncName(typedefName) : "";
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
      found |= derived->getName() == typedefName ||
               (!c11.empty() && derived->getName() == c11);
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
                        llvm::StringRef typedefName = "pthread_mutex_t",
                        bool allowC11 = false) {
  using namespace llvm;
  Type *storage = g.getValueType();
  // A sole field at offset zero occupies the same opaque object. Never
  // admit adjacent fields, whose ordinary accesses need separate ranges.
  while (auto *wrapper = dyn_cast<StructType>(storage)) {
    if (!allowC11 && c11SyncType(wrapper)) return false;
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
      g.getValueType()), /*allowWrapper=*/true, allowC11);
}

inline bool defaultMutex(const llvm::GlobalVariable &g) {
  return g.hasInitializer() && g.getInitializer()->isNullValue() &&
         !g.isConstant() && !g.isThreadLocal() && !g.isExternallyInitialized() && globalMutex(g);
}

} // namespace vereda::ir
