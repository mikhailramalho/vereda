// Stage ir: debug-info helpers. Source locations come from clang's -g output.
#pragma once
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/SmallString.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/BinaryFormat/Dwarf.h>
#include <llvm/Demangle/Demangle.h>
#include <llvm/IR/DebugInfoMetadata.h>
#include <llvm/IR/DebugLoc.h>
#include <llvm/IR/DebugProgramInstruction.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Instruction.h>
#include <llvm/IR/Instructions.h>
#include <llvm/Support/Path.h>
#include <deque>
#include <optional>
#include <string>

namespace vereda::ir {

// Number of low bits retained for each partially observed source local.
// Key by declaration so replacing the SSA definition cannot lose the limit.
struct WitnessBits {
  llvm::DenseMap<const llvm::DIVariable *, unsigned> low;
};

// A source location in ESBMC's spelling: "file F line L column C function Fn".
struct SourceLoc {
  std::string file;
  unsigned line = 0;
  unsigned col = 0;
  std::string function;

  std::string str() const {
    std::string out = "file " + file + " line " + std::to_string(line);
    if (col)
      out += " column " + std::to_string(col);
    return out + " function " + function;
  }

  std::string display() const {
    SourceLoc loc = *this;
    loc.function = llvm::demangle(function);
    if (loc.file.empty() || loc.file == "<unknown>")
      return "function " + loc.function;
    return loc.str();
  }
};

// name in directory dir, as one path.
inline std::string joinedPath(llvm::StringRef dir, llvm::StringRef name) {
  llvm::SmallString<256> path;
  if (!llvm::sys::path::is_absolute(name))
    path = dir;
  llvm::sys::path::append(path, name);
  return std::string(path);
}

// A file's name in locations: the compile unit's own spelling when it is the
// unit's main file, as the user named it, else its full path. clang may split
// a path that shares a prefix with its working directory into that prefix
// and a relative rest (#85), so the names are compared joined. Built once per
// file and unit, as the walk asks again at every step: the metadata is
// uniqued and lives as long as the driver's one LLVMContext.
inline const std::string &fileName(const llvm::DIFile *file, const llvm::DILocalScope *scope) {
  const llvm::DISubprogram *sp = scope->getSubprogram();
  const llvm::DICompileUnit *cu = sp ? sp->getUnit() : nullptr;
  static std::deque<std::string> storage;
  static llvm::DenseMap<std::pair<const llvm::DIFile *, const llvm::DICompileUnit *>, size_t> cache;
  auto [it, inserted] = cache.try_emplace({file, cu}, storage.size());
  if (inserted) {
    std::string path = file ? joinedPath(file->getDirectory(), file->getFilename()) : "";
    storage.push_back(cu && path == joinedPath(cu->getDirectory(), cu->getFilename())
                          ? cu->getFilename().str()
                          : std::move(path));
  }
  return storage[it->second];
}

// A subprogram's name as its function's: the linkage name when it has one.
inline llvm::StringRef subprogramName(const llvm::DISubprogram *sp) {
  return sp->getLinkageName().empty() ? sp->getName() : sp->getLinkageName();
}

// The function code at loc belongs to: for code inlined into function, the
// callee its scope is in, so that ids, traces and witnesses name the same
// function whether or not a call was inlined.
inline llvm::StringRef functionAt(const llvm::DILocation *loc, llvm::StringRef function) {
  if (!loc || !loc->getInlinedAt())
    return function;
  return subprogramName(loc->getScope()->getSubprogram());
}

inline SourceLoc location(const llvm::DebugLoc &loc, llvm::StringRef function) {
  if (!loc)
    return {"<unknown>", 0, 0, function.str()};
  return {fileName(loc->getFile(), loc->getScope()), loc.getLine(), loc.getCol(),
          functionAt(loc, function).str()};
}

// Also preserve the source function when the input has no debug locations.
inline llvm::StringRef sourceFunction(const llvm::Instruction &inst) {
  if (auto *origin = inst.getMetadata("vereda.check.origin"))
    return llvm::cast<llvm::MDString>(origin->getOperand(0))->getString();
  return inst.getFunction()->getName();
}

inline SourceLoc location(const llvm::Instruction &inst) {
  return location(inst.getDebugLoc(), sourceFunction(inst));
}

inline std::optional<std::string>
memberPath(const llvm::DIType *ty, uint64_t off, uint64_t size, bool &isUnsigned,
           llvm::function_ref<std::optional<uint64_t>(const llvm::DIVariable *)> length = {},
           const llvm::DIType **scalar = nullptr);

// A #dbg_value record that assigns one whole value to a source variable, or
// to the member of one that a fragment covers (name is then its path).
struct DbgAssign {
  std::string name;
  const llvm::Value *value;
  bool isUnsigned;
  SourceLoc loc;
  const llvm::DIType *type; // of the variable, or of the member a fragment covers
  bool artificial; // a variable the compiler made, such as a VLA's length
};

// Identity and a whole pointer value for source-variable leak roots. Anything
// the record cannot describe exactly leaves value null, retaining the caller's
// conservative roots for this variable instead of retiring an older value.
using DebugRootVariable = std::pair<const llvm::DILocalVariable *, const llvm::DILocation *>;
struct DebugRootRecord {
  DebugRootVariable variable;
  const llvm::Value *value = nullptr;
};

inline std::optional<DebugRootRecord> debugRootRecord(const llvm::DbgRecord &rec) {
  auto *d = llvm::dyn_cast<llvm::DbgVariableRecord>(&rec);
  if (!d)
    return std::nullopt;
  DebugRootRecord root{
      {d->getVariable(), d->getDebugLoc() ? d->getDebugLoc()->getInlinedAt() : nullptr}};
  if (d->isDbgValue() && !d->hasArgList() && d->getNumVariableLocationOps() == 1 &&
      !d->getExpression()->getNumElements()) {
    const llvm::Value *v = d->getVariableLocationOp(0);
    if (v && v->getType()->isPointerTy() && !llvm::isa<llvm::UndefValue>(v))
      root.value = v;
  }
  return root;
}

inline std::optional<DbgAssign> dbgAssign(const llvm::DbgRecord &rec) {
  auto *dvr = llvm::dyn_cast<llvm::DbgVariableRecord>(&rec);
  if (!dvr || !dvr->isDbgValue() || dvr->hasArgList() || dvr->getNumVariableLocationOps() != 1)
    return std::nullopt;
  // Nothing but a fragment, as SROA leaves for each member of an aggregate
  // it splits (#311).
  std::optional<llvm::DIExpression::FragmentInfo> fragment =
      dvr->getExpression()->getFragmentInfo();
  if (dvr->getExpression()->getNumElements() != (fragment ? 3 : 0))
    return std::nullopt;
  const llvm::Value *v = dvr->getVariableLocationOp(0);
  if (!v)
    return std::nullopt;
  // A value a pass removed is poison: no assignment.
  if (llvm::isa<llvm::UndefValue>(v))
    return std::nullopt;
  // A parameter receiving its own argument is the call, not an assignment;
  // ESBMC shows none. Another value, another parameter's included, is one.
  if (auto *arg = llvm::dyn_cast<llvm::Argument>(v);
      arg && dvr->getVariable()->getArg() == arg->getArgNo() + 1 &&
      arg->getParent() == dvr->getFunction())
    return std::nullopt;
  bool isUnsigned = false;
  std::string name = dvr->getVariable()->getName().str();
  const llvm::DIType *type = dvr->getVariable()->getType();
  if (fragment) { // the member the fragment covers, as a store to it shows
    if (fragment->OffsetInBits % 8 || fragment->SizeInBits % 8)
      return std::nullopt;
    std::optional<std::string> path = memberPath(dvr->getVariable()->getType(),
                                                 fragment->OffsetInBits / 8,
                                                 fragment->SizeInBits / 8, isUnsigned, {}, &type);
    if (!path)
      return std::nullopt;
    name += *path;
  } else if (auto *basic =
                 llvm::dyn_cast_or_null<llvm::DIBasicType>(dvr->getVariable()->getType())) {
    isUnsigned = basic->getEncoding() == llvm::dwarf::DW_ATE_unsigned ||
                 basic->getEncoding() == llvm::dwarf::DW_ATE_unsigned_char ||
                 basic->getEncoding() == llvm::dwarf::DW_ATE_boolean;
  }
  // mem2reg leaves many records at line 0; the declaration is the next best place.
  const llvm::DILocalVariable *var = dvr->getVariable();
  llvm::StringRef function = functionAt(dvr->getDebugLoc(), dvr->getFunction()->getName());
  SourceLoc loc = dvr->getDebugLoc() && dvr->getDebugLoc().getLine() != 0
                      ? location(dvr->getDebugLoc(), function)
                      : SourceLoc{fileName(var->getFile(), var->getScope()), var->getLine(), 0,
                                  function.str()};
  return DbgAssign{std::move(name), v, isUnsigned, std::move(loc), type, var->isArtificial()};
}

// A conditional branch clang made for the condition of an if, while or for
// statement, read from the names it gives the blocks (kept by
// -fno-discard-value-names; InstCombine may swap the successors, and loop
// simplification may split them, but the names stay): the value of the
// whole condition when the branch takes each successor. A branch on an
// operand of && or || that goes on to the next operand (land.lhs.true,
// lor.lhs.false) decides nothing there. loc is the keyword of a loop; for
// an if, the start of its condition, where clang opens the if's lexical
// block. A do-while is left out: CPAchecker 4.3 refutes a witness with a
// branching waypoint for one, at its do or its while.
struct BranchSite {
  SourceLoc loc;
  std::optional<bool> taken[2];
};

inline std::optional<BranchSite> branchSite(const llvm::CondBrInst &br) {
  static const std::pair<llvm::StringRef, bool> blocks[] = {
      {"if.then", true},    {"if.else", false}, {"if.end", false}, {"while.body", true},
      {"while.end", false}, {"for.body", true}, {"for.end", false},
      {"for.cond.cleanup", false}}; // the lifetime markers of a for's own variables
  BranchSite site;
  bool isIf = false;
  for (unsigned i = 0; i < 2; ++i)
    for (auto &[name, value] : blocks)
      if (br.getSuccessor(i)->getName().starts_with(name)) {
        site.taken[i] = value;
        isIf = name.starts_with("if.");
      }
  const llvm::DILocation *loc = br.getDebugLoc();
  if ((!site.taken[0] && !site.taken[1]) || !loc)
    return std::nullopt;
  site.loc = location(br.getDebugLoc(), br.getFunction()->getName());
  if (isIf) {
    auto *block = llvm::dyn_cast<llvm::DILexicalBlock>(loc->getScope());
    if (!block)
      return std::nullopt;
    site.loc.line = block->getLine();
    site.loc.col = block->getColumn();
  }
  return site;
}

// ty without typedefs and qualifiers.
inline const llvm::DIType *stripTypedefs(const llvm::DIType *ty) {
  while (auto *d = llvm::dyn_cast_or_null<llvm::DIDerivedType>(ty)) {
    unsigned tag = d->getTag();
    if (tag != llvm::dwarf::DW_TAG_typedef && tag != llvm::dwarf::DW_TAG_const_type &&
        tag != llvm::dwarf::DW_TAG_volatile_type && tag != llvm::dwarf::DW_TAG_restrict_type &&
        tag != llvm::dwarf::DW_TAG_atomic_type)
      break;
    ty = d->getBaseType();
  }
  return ty;
}

// The path from a variable of debug type ty to the scalar a store of size
// bytes at byte offset off writes, as C spells it ("[2][0].x"), and whether
// that scalar is unsigned. None when no single scalar of that size is there:
// a bitfield (its store writes the whole unit), a partial or spanning write,
// an array whose length is not constant but in its outermost dimension (a
// VLA's, which no index needs) or in one length gives the run's length of.
// A union member is the first whose
// size the store matches: members of one size cannot be told apart, as clang
// addresses them all through the first.
inline std::optional<std::string>
memberPath(const llvm::DIType *ty, uint64_t off, uint64_t size, bool &isUnsigned,
           llvm::function_ref<std::optional<uint64_t>(const llvm::DIVariable *)> length,
           const llvm::DIType **scalar) {
  std::string path;
  isUnsigned = false;
  for (ty = stripTypedefs(ty); ty; ty = stripTypedefs(ty)) {
    auto *c = llvm::dyn_cast<llvm::DICompositeType>(ty);
    if (c && c->getTag() == llvm::dwarf::DW_TAG_array_type) {
      const llvm::DIType *elem = stripTypedefs(c->getBaseType());
      uint64_t stride = elem ? elem->getSizeInBits() / 8 : 0;
      llvm::SmallVector<uint64_t, 4> counts; // one per dimension, outermost first
      for (llvm::DINode *n : c->getElements())
        if (auto *r = llvm::dyn_cast<llvm::DISubrange>(n)) {
          auto *count = llvm::dyn_cast_if_present<llvm::ConstantInt *>(r->getCount());
          auto *var = llvm::dyn_cast_if_present<llvm::DIVariable *>(r->getCount());
          std::optional<uint64_t> n = count ? count->getZExtValue()
                                      : counts.empty() ? 0 // no index needs it
                                      : var && length ? length(var)
                                                      : std::nullopt;
          if (!n || (!*n && !counts.empty())) // an inner length not known
            return std::nullopt;
          counts.push_back(*n);
        }
      if (!stride || counts.empty())
        return std::nullopt;
      for (size_t d = 0; d < counts.size(); ++d) {
        uint64_t inner = stride;
        for (size_t e = d + 1; e < counts.size(); ++e)
          inner *= counts[e];
        path += "[" + std::to_string(off / inner) + "]";
        off %= inner;
      }
      ty = elem;
      continue;
    }
    if (c && (c->getTag() == llvm::dwarf::DW_TAG_structure_type ||
              c->getTag() == llvm::dwarf::DW_TAG_class_type ||
              c->getTag() == llvm::dwarf::DW_TAG_union_type)) {
      const llvm::DIDerivedType *member = nullptr;
      bool exact = false;
      for (llvm::DINode *n : c->getElements()) {
        auto *m = llvm::dyn_cast<llvm::DIDerivedType>(n);
        if (!m || m->getTag() != llvm::dwarf::DW_TAG_member || m->isStaticMember())
          continue;
        uint64_t start = m->getOffsetInBits() / 8, bytes = (m->getSizeInBits() + 7) / 8;
        if (start > off || off + size > start + bytes)
          continue;
        if (m->isBitField())
          return std::nullopt;
        // Prefer the first member the store fills exactly (a union's int
        // over its char).
        bool fills = start == off && bytes == size;
        if (!member || (fills && !exact)) {
          member = m;
          exact = fills;
        }
      }
      if (!member)
        return std::nullopt;
      path += "." + member->getName().str();
      off -= member->getOffsetInBits() / 8;
      ty = member->getBaseType();
      continue;
    }
    // A scalar: the store must write all of it, except that an x86 long
    // double's 10 bytes fill the 12 or 16 of its type.
    auto *b = llvm::dyn_cast<llvm::DIBasicType>(ty);
    bool x87 = b && b->getEncoding() == llvm::dwarf::DW_ATE_float && size == 10;
    if (off != 0 || (ty->getSizeInBits() != size * 8 && !x87))
      return std::nullopt;
    if (b)
      isUnsigned = b->getEncoding() == llvm::dwarf::DW_ATE_unsigned ||
                   b->getEncoding() == llvm::dwarf::DW_ATE_unsigned_char ||
                   b->getEncoding() == llvm::dwarf::DW_ATE_boolean;
    if (scalar)
      *scalar = ty;
    return path;
  }
  return std::nullopt;
}

// The metadata on an alloca naming the variable its declare named before the
// passes (load.cpp, tagDeclaredAllocas).
inline constexpr const char *DeclaredVariable = "vereda.declared";
inline const llvm::DILocalVariable *declaredVariable(const llvm::AllocaInst &a) {
  const llvm::MDNode *md = a.getMetadata(DeclaredVariable);
  return md ? llvm::dyn_cast<llvm::DILocalVariable>(md->getOperand(0)) : nullptr;
}

// The metadata on an alloca that may be accessed where its life has ended
// (load.cpp, keepExpiredLocals), whose life the walker therefore follows.
inline constexpr const char *AccessedAfterEnd = "vereda.accessed-after-end";

// What a pointer of debug type ty points to: its base type, null for void *
// (or for ty not a pointer).
inline const llvm::DIType *pointee(const llvm::DIType *ty) {
  auto *d = llvm::dyn_cast_or_null<llvm::DIDerivedType>(stripTypedefs(ty));
  return d && d->getTag() == llvm::dwarf::DW_TAG_pointer_type ? d->getBaseType() : nullptr;
}

// Only plain locals at the function's own lexical scope can name a holder.
// Keep address-based, fragmented, inlined and unknown locations out.
inline bool debugPointerLocal(const llvm::DbgRecord &rec, const DbgAssign &a,
                              unsigned pointerBits) {
  auto *d = llvm::dyn_cast<llvm::DbgVariableRecord>(&rec);
  if (!d || !d->getFunction()->getSubprogram() || d->getVariable()->getArg() ||
      d->getVariable()->getScope() != d->getFunction()->getSubprogram() ||
      d->getExpression()->getNumElements() || !d->getDebugLoc() ||
      d->getDebugLoc().getInlinedAt() || !a.loc.line || a.loc.file.empty() ||
      d->getDebugLoc().getScope() != d->getFunction()->getSubprogram() || a.artificial ||
      (!a.value->getType()->isPointerTy() ||
       a.value->getType()->getPointerAddressSpace() != 0))
    return false;
  llvm::StringRef name = d->getVariable()->getName();
  if (name.empty() || (!llvm::isAlpha(name.front()) && name.front() != '_') ||
      llvm::any_of(name, [](char c) { return !llvm::isAlnum(c) && c != '_'; }))
    return false;
  const llvm::DIType *target = pointee(a.type);
  auto *pointer = llvm::dyn_cast_or_null<llvm::DIDerivedType>(stripTypedefs(a.type));
  return pointer && pointer->getTag() == llvm::dwarf::DW_TAG_pointer_type &&
         pointer->getSizeInBits() == pointerBits && target &&
         !llvm::isa<llvm::DISubroutineType>(target);
}

// Whether a and b, without typedefs and qualifiers, are one C type. Each
// compile unit has its own nodes, so types are compared by what C compares.
inline bool sameType(const llvm::DIType *a, const llvm::DIType *b) {
  for (;;) {
    a = stripTypedefs(a);
    b = stripTypedefs(b);
    if (a == b)
      return true;
    if (!a || !b || a->getTag() != b->getTag() || a->getSizeInBits() != b->getSizeInBits())
      return false;
    if (auto *x = llvm::dyn_cast<llvm::DIBasicType>(a))
      return x->getName() == b->getName();
    if (auto *x = llvm::dyn_cast<llvm::DIDerivedType>(a)) {
      a = x->getBaseType();
      b = llvm::cast<llvm::DIDerivedType>(b)->getBaseType();
      continue;
    }
    return !a->getName().empty() && a->getName() == b->getName();
  }
}

// The path from a variable of debug type ty to the subobject of type target
// at byte offset off, as C spells its address after the "&" and the name
// ("[2].x", "" for the variable itself); with no target (void *), the
// outermost subobject that starts there. None where no such subobject starts
// there, or an array's length is not constant.
inline std::optional<std::string> addressPath(const llvm::DIType *ty, uint64_t off,
                                              const llvm::DIType *target) {
  std::string path;
  for (ty = stripTypedefs(ty); ty; ty = stripTypedefs(ty)) {
    if (off == 0 && (!target || sameType(ty, target)))
      return path;
    auto *c = llvm::dyn_cast<llvm::DICompositeType>(ty);
    if (c && c->getTag() == llvm::dwarf::DW_TAG_array_type) {
      const llvm::DIType *elem = stripTypedefs(c->getBaseType());
      uint64_t stride = elem ? elem->getSizeInBits() / 8 : 0;
      llvm::SmallVector<uint64_t, 4> counts;
      for (llvm::DINode *n : c->getElements())
        if (auto *r = llvm::dyn_cast<llvm::DISubrange>(n)) {
          auto *count = llvm::dyn_cast_if_present<llvm::ConstantInt *>(r->getCount());
          if (!count)
            return std::nullopt;
          counts.push_back(count->getZExtValue());
        }
      if (!stride || counts.empty())
        return std::nullopt;
      for (size_t d = 0; d < counts.size(); ++d) {
        uint64_t inner = stride;
        for (size_t e = d + 1; e < counts.size(); ++e)
          inner *= counts[e];
        path += "[" + std::to_string(off / inner) + "]";
        off %= inner;
      }
      ty = elem;
      continue;
    }
    if (c && (c->getTag() == llvm::dwarf::DW_TAG_structure_type ||
              c->getTag() == llvm::dwarf::DW_TAG_class_type ||
              c->getTag() == llvm::dwarf::DW_TAG_union_type)) {
      // A union's member of the target type, else the first that holds off.
      const llvm::DIDerivedType *member = nullptr;
      for (llvm::DINode *n : c->getElements()) {
        auto *m = llvm::dyn_cast<llvm::DIDerivedType>(n);
        if (!m || m->getTag() != llvm::dwarf::DW_TAG_member || m->isStaticMember() ||
            m->isBitField())
          continue;
        uint64_t start = m->getOffsetInBits() / 8, bytes = (m->getSizeInBits() + 7) / 8;
        if (start > off || off >= start + bytes)
          continue;
        if (!member || (start == off && sameType(m->getBaseType(), target)))
          member = m;
      }
      if (!member)
        return std::nullopt;
      path += "." + member->getName().str();
      off -= member->getOffsetInBits() / 8;
      ty = member->getBaseType();
      continue;
    }
    return std::nullopt;
  }
  return std::nullopt;
}

} // namespace vereda::ir
