#include "analysis/source_invariant.h"
#include "analysis/recurrences.h"
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/Analysis/LoopInfo.h>
#include <llvm/IR/CFG.h>
#include <llvm/IR/Dominators.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Module.h>
#include <llvm/Support/Path.h>
#include <llvm/IR/Operator.h>

using namespace llvm;

namespace vereda::analysis {
WitnessDeclarations::WitnessDeclarations(StringRef text) {
  if (text.empty())
    return;
  auto parsed = json::parse(text);
  if (parsed)
    value = std::move(*parsed);
  else
    consumeError(parsed.takeError());
}

namespace {
enum class NameUse { Integer, Pointer, Object };

using Variable = SourceInvariantCache::Variable;

// LCSSA can leave the source variable's last debug assignment at the old
// header. A phi whose incoming operands are all identical copies precisely
// that SSA value, including on a loop's final condition visit.
const Value *withoutCopies(const Value *value) {
  SmallPtrSet<const Value *, 8> seen;
  while (auto *phi = dyn_cast<PHINode>(value)) {
    if (!seen.insert(value).second || !phi->getNumIncomingValues())
      break;
    const Value *incoming = phi->getIncomingValue(0);
    // Undef can choose differently at each use; a debug kill is not an
    // assignment of a stable snapshot. Poison is an UndefValue as well.
    if (incoming == value || isa<UndefValue>(incoming) ||
        any_of(phi->incoming_values(), [&](const Value *v) {
          return v != incoming;
        }))
      break;
    value = incoming;
  }
  return value;
}

bool identifier(StringRef name) {
  return !name.empty() && (isAlpha(name.front()) || name.front() == '_') &&
         all_of(name, [](char c) { return isAlnum(c) || c == '_'; });
}

bool contains(const DIScope *outer, const DIScope *inner) {
  for (; inner; inner = inner->getScope())
    if (inner == outer)
      return true;
  return false;
}

// The name denotes today's value at the annotation, even if the term
// denotes a preheader snapshot. Walk backwards from all predecessors,
// including backedges, stopping at the load on each path.
const GlobalVariable *stableCell(const LoadInst &load, const BasicBlock *header) {
  auto *g = dyn_cast<GlobalVariable>(load.getPointerOperand());
  if (!g || !load.isSimple() || g->getValueType() != load.getType() ||
      g->isThreadLocal() || g->isExternallyInitialized())
    return nullptr;
  // A defined object with no address uses or stores cannot be clobbered
  // even by an opaque call.
  if (g->hasInitializer() && all_of(g->users(), [](const User *u) {
        auto *read = dyn_cast<LoadInst>(u);
        return read && read->isSimple();
      }))
    return g;
  SmallVector<const BasicBlock *> work;
  SmallPtrSet<const BasicBlock *, 16> seen;
  append_range(work, predecessors(header));
  while (!work.empty()) {
    auto *block = work.pop_back_val();
    if (!seen.insert(block).second)
      continue;
    for (const Instruction &i : reverse(*block)) {
      if (&i == &load)
        break;
      if (i.mayWriteToMemory())
        return nullptr;
    }
    if (block != load.getParent())
      append_range(work, predecessors(block));
  }
  return g;
}

// The source name and linkage identify a declaration within its original CU.
// LLVM may rename internal symbols while linking; those names are not C names.
std::string unitPath(const DICompileUnit *unit) {
  if (!unit || !unit->getFile())
    return {};
  SmallString<256> path(unit->getFile()->getFilename());
  if (!sys::path::is_absolute(path)) {
    path = unit->getFile()->getDirectory();
    sys::path::append(path, unit->getFile()->getFilename());
  }
  sys::path::remove_dots(path, true);
  return path.str().str();
}

// The variables declared inside a function: its parameters, locals and
// static locals. Clang retains them even when optimisation erased their IR.
SmallVector<const DIVariable *> nestedVariables(const DISubprogram &sp) {
  SmallVector<const DIVariable *> result;
  for (const MDNode *node : sp.getRetainedNodes()) {
    if (auto *expression = dyn_cast<DIGlobalVariableExpression>(node))
      node = expression->getVariable();
    if (auto *var = dyn_cast<DIVariable>(node))
      result.push_back(var);
  }
  return result;
}

// What Clang says about naming a file-scope object inside a function.
enum class Binding { Unknown, Declared, Hidden };

Binding binding(const Function &f, const GlobalVariable &g, const DIGlobalVariable &global,
                const WitnessDeclarations &declarations, NameUse use) {
  auto *sp = f.getSubprogram();
  if (!sp || !sp->getUnit() || !isa<DICompileUnit>(global.getScope()))
    return Binding::Unknown;
  const auto *records = declarations.records();
  if (!records)
    return Binding::Unknown;
  for (const auto &record : *records) {
    auto *r = record.getAsObject();
    if (!r || r->getString("unit") != unitPath(sp->getUnit()))
      continue;
    auto *objects = r->getObject("objects");
    auto *object = objects ? objects->getObject(global.getName()) : nullptr;
    auto *functions = r->getObject("functions");
    auto *function = functions ? functions->getObject(sp->getName()) : nullptr;
    if (!object || !function || function->getBoolean("local") != f.hasLocalLinkage())
      continue;
    auto *lines = function->getObject("lines");
    auto *definition = lines ? lines->getObject(std::to_string(sp->getLine())) : nullptr;
    auto *nested = definition ? definition->getObject("nested") : nullptr;
    if (!nested)
      continue;
    // checkedName compares the scopes of the variables debug information has.
    // It has no reliable scope for a typedef or an enumerator, and nothing on
    // a local that a goto or switch jumps over. Clang can emit one variable
    // several times, as in a range initialiser, so count the lines.
    DenseSet<unsigned> known;
    for (const DIVariable *var : nestedVariables(*sp))
      if (var->getName() == global.getName())
        known.insert(var->getLine());
    if (nested->getInteger(global.getName()).value_or(0) > int64_t(known.size()))
      return Binding::Hidden;
    if (object->getBoolean("local") != g.hasLocalLinkage() ||
        definition->getInteger("order") < object->getInteger("order"))
      continue;
    // Clang has checked compatible declarations for this binding. Pointer and
    // object uses also admit arrays and derived types; checkedName validates
    // their debug type and qualifications separately.
    if (use == NameUse::Integer) {
      auto *type = dyn_cast_or_null<DIBasicType>(ir::stripTypedefs(global.getType()));
      auto sourceType = object->getString("type");
      if (!type || !sourceType)
        continue;
      StringRef spelling = *sourceType;
      spelling.consume_front("const ");
      if (spelling != type->getName())
        continue;
    }
    if (g.hasLocalLinkage()) {
      if (global.getScope() != sp->getUnit())
        continue;
    } else if (g.getName() != global.getName()) {
      continue;
    }
    return Binding::Declared;
  }
  return Binding::Unknown;
}

std::optional<Variable> checkedName(const DIVariable *var, const Function &f,
                                    const DILocation *point, unsigned width,
                                    NameUse use = NameUse::Integer,
                                    bool declarationIdentity = false) {
  if (!var || !identifier(var->getName()))
    return std::nullopt;
  if (isa<DILocalScope>(var->getScope()) && !contains(var->getScope(), point->getScope()))
    return std::nullopt;
  if (auto *local = dyn_cast<DILocalVariable>(var)) {
    // Validators insert the annotation before the loop keyword. A for
    // initializer's declaration is not in scope at that insertion point.
    if (auto *scope = dyn_cast<DILexicalBlock>(local->getScope());
        scope && scope->getLine() == point->getLine() &&
        scope->getColumn() == point->getColumn())
      return std::nullopt;
    if (local->isArtificial() || !contains(local->getScope(), point->getScope()) ||
        local->getLine() > point->getLine())
      return std::nullopt;
  }
  auto clashes = [&](const DIVariable *other) {
    if (!other || other == var || other->getName() != var->getName())
      return false;
    // Only an enclosing scope can introduce a binding at this point.
    // Keep rejecting incomplete or foreign scope information.
    auto *scope = dyn_cast_or_null<DILocalScope>(other->getScope());
    return !scope || scope->getSubprogram() != f.getSubprogram() ||
           contains(scope, point->getScope());
  };
  if (auto *sp = f.getSubprogram())
    if (any_of(nestedVariables(*sp), clashes))
      return std::nullopt;
  for (const Instruction &i : instructions(f)) {
    if (auto *a = dyn_cast<AllocaInst>(&i); a && clashes(ir::declaredVariable(*a)))
      return std::nullopt;
    for (const DbgRecord &rec : i.getDbgRecordRange())
      if (auto *d = dyn_cast<DbgVariableRecord>(&rec); d && clashes(d->getVariable()))
        return std::nullopt;
  }
  // A proven file-scope binding distinguishes otherwise identical names in
  // other CUs. Without that evidence keep the original ambiguity check.
  if (!declarationIdentity) {
    for (const GlobalVariable &global : f.getParent()->globals()) {
      SmallVector<DIGlobalVariableExpression *, 2> debug;
      global.getDebugInfo(debug);
      for (const auto *d : debug)
        if (d->getVariable() != var && d->getVariable()->getName() == var->getName())
          return std::nullopt;
    }
  }
  const DIType *qualified = var->getType();
  while (auto *derived = dyn_cast_or_null<DIDerivedType>(qualified)) {
    if (derived->getTag() == dwarf::DW_TAG_volatile_type ||
        derived->getTag() == dwarf::DW_TAG_atomic_type)
      return std::nullopt;
    if (derived->getTag() == dwarf::DW_TAG_pointer_type)
      break;
    qualified = derived->getBaseType();
  }
  if (use == NameUse::Object)
    return qualified ? std::optional<Variable>(Variable{var->getName().str(), false, var})
                     : std::nullopt;
  if (use == NameUse::Pointer) {
    auto *pointer = dyn_cast_or_null<DIDerivedType>(qualified);
    if (!pointer || pointer->getTag() != dwarf::DW_TAG_pointer_type ||
        pointer->getSizeInBits() != width ||
        isa_and_nonnull<DISubroutineType>(ir::stripTypedefs(pointer->getBaseType())))
      return std::nullopt;
    return Variable{var->getName().str(), false, var};
  }
  auto *type = dyn_cast_or_null<DIBasicType>(ir::stripTypedefs(var->getType()));
  if (!type || type->getSizeInBits() != width)
    return std::nullopt;
  unsigned encoding = type->getEncoding();
  bool uns = encoding == dwarf::DW_ATE_unsigned || encoding == dwarf::DW_ATE_unsigned_char;
  if (!uns && encoding != dwarf::DW_ATE_signed && encoding != dwarf::DW_ATE_signed_char)
    return std::nullopt;
  return Variable{var->getName().str(), uns, var};
}

std::optional<Variable> findVariable(const Value *value, const Candidate &c,
                                 const DILocation *point, unsigned width,
                                 const DominatorTree &dt,
                                 const WitnessDeclarations &declarations, NameUse use = NameUse::Integer) {
  const Function &f = *c.header->getParent();
  const DILocalVariable *var = nullptr;
  if (auto *g = dyn_cast<GlobalVariable>(value)) {
    SmallVector<DIGlobalVariableExpression *, 2> debug;
    g->getDebugInfo(debug);
    if (debug.size() != 1 || debug[0]->getExpression()->getNumElements())
      return std::nullopt;
    auto *global = debug[0]->getVariable();
    if (g->getName() != global->getName() && !g->hasLocalLinkage())
      return std::nullopt;
    Binding found = binding(f, *g, *global, declarations, use);
    if (found == Binding::Hidden)
      return std::nullopt;
    bool declared = found == Binding::Declared;
    // Without AST evidence retain the conservative definition-location rule.
    // An internal definition in another CU never establishes source visibility.
    auto *sp = f.getSubprogram();
    if (!declared && (global->getFile() != point->getFile() || !global->getLine() ||
        global->getLine() >= point->getLine() || !sp ||
        (isa<DICompileUnit>(global->getScope()) && global->getScope() != sp->getUnit())))
      return std::nullopt;
    return checkedName(global, f, point, width, use, declared);

  } else {
    auto *phi = dyn_cast<PHINode>(value);
    bool headerPhi = phi && phi->getParent() == c.header;
    if (!headerPhi) {
      if (auto *arg = dyn_cast<Argument>(value)) {
        if (arg->getParent() != &f)
          return std::nullopt;
      } else if (auto *inst = dyn_cast<Instruction>(value)) {
        if (inst->getFunction() != &f || inst->getParent() == c.header ||
            !dt.dominates(inst->getParent(), c.header))
          return std::nullopt;
      } else {
        return std::nullopt;
      }
    }
    // A dominating SSA value may be an old source value. On every path to
    // the annotation, the last assignment must still name this exact value.
    // Earlier assignments (including a callee's input or an inner counter's
    // initial value) do not invalidate a subsequent, dominating assignment.
    auto unchanged = [&](const DILocalVariable *local) {
      // Address and fragment locations can change through memory without
      // another debug assignment. Keep the original refusal of mixed or
      // compound location histories; reaching values alone cannot frame them.
      for (const Instruction &i : instructions(f))
        for (const DbgRecord &rec : i.getDbgRecordRange())
          if (auto *d = dyn_cast<DbgVariableRecord>(&rec);
              d && d->getVariable() == local &&
              (!d->isDbgValue() || d->hasArgList() ||
               d->getNumVariableLocationOps() != 1 ||
               d->getExpression()->getNumElements()))
            return false;
      SmallVector<const BasicBlock *> work;
      SmallPtrSet<const BasicBlock *, 16> seen;
      append_range(work, predecessors(c.header));
      while (!work.empty()) {
        const BasicBlock *block = work.pop_back_val();
        if (!seen.insert(block).second)
          continue;
        bool assigned = false;
        for (const Instruction &i : reverse(*block)) {
          for (const DbgRecord &rec : reverse(i.getDbgRecordRange())) {
            auto *d = dyn_cast<DbgVariableRecord>(&rec);
            if (!d || d->getVariable() != local)
              continue;
            if (!d->isDbgValue() || d->isKillLocation() || d->hasArgList() ||
                d->getNumVariableLocationOps() != 1 ||
                d->getExpression()->getNumElements() ||
                withoutCopies(d->getVariableLocationOp(0)) != withoutCopies(value) ||
                !d->getDebugLoc() || d->getDebugLoc().getInlinedAt())
              return false;
            assigned = true;
            break;
          }
          if (assigned)
            break;
        }
        if (!assigned) {
          if (pred_empty(block))
            return false;
          append_range(work, predecessors(block));
        }
      }
      return true;
    };
    for (const Instruction &i : instructions(f)) {
      if (headerPhi && i.getParent() != c.header)
        continue;
      if (!headerPhi && (i.getParent() == c.header ||
          !dt.dominates(i.getParent(), c.header)))
        continue;
      for (const DbgRecord &rec : i.getDbgRecordRange()) {
        auto *d = dyn_cast<DbgVariableRecord>(&rec);
        if (!d || !d->isDbgValue() || d->isKillLocation() || d->hasArgList() ||
            d->getNumVariableLocationOps() != 1 || d->getExpression()->getNumElements() ||
            (headerPhi ? d->getVariableLocationOp(0) != value
                       : withoutCopies(d->getVariableLocationOp(0)) != withoutCopies(value)) ||
            !d->getDebugLoc() ||
            d->getDebugLoc().getInlinedAt())
          continue;
        if (!headerPhi) {
          // Multiple current aliases are interchangeable. Check each
          // independently so an out-of-scope copy cannot hide a valid one.
          if (unchanged(d->getVariable()))
            if (auto name = checkedName(d->getVariable(), f, point, width, use))
              return name;
          continue;
        }
        if (var && var != d->getVariable())
          return std::nullopt;
        var = d->getVariable();
      }
      if (headerPhi && !isa<PHINode>(i))
        break;
    }
  }
  if (!var)
    if (auto *load = dyn_cast<LoadInst>(value))
      if (auto *cell = stableCell(*load, c.header))
        return findVariable(cell, c, point, width, dt, declarations, use);
  return checkedName(var, f, point, width, use);
}

// Cache failures as well as successful bindings. Candidate proofs often
// reuse one variable across many ranges and projected expressions.
std::optional<Variable> variable(const Value *value, const Candidate &c,
                                 const DILocation *point, unsigned width,
                                 const DominatorTree &dt, const WitnessDeclarations &declarations,
                                 SourceInvariantCache &cache, NameUse use = NameUse::Integer) {
  SourceInvariantCache::Key key{c.header, value, width, unsigned(use)};
  auto [it, fresh] = cache.bindings.try_emplace(key);
  if (fresh)
    it->second = findVariable(value, c, point, width, dt, declarations, use);
  return it->second;
}

std::string number(const APInt &x, bool uns) {
  if (uns)
    return std::to_string(x.getZExtValue()) + "ULL";
  int64_t n = x.getSExtValue();
  if (n == INT64_MIN)
    return "(-9223372036854775807LL - 1LL)";
  return std::to_string(n) + "LL";
}
}

std::optional<std::pair<ir::SourceLoc, std::string>> sourceInvariant(
    const Candidate &c, const WitnessDeclarations &declarations, const ir::WitnessBits *bits,
    SourceInvariantCache *cache) {
  if (!c.memoryTerms.empty() || !c.header || c.positiveProduct || c.prefixStore || c.witness ||
      c.condition)
    return std::nullopt;
  Function &f = *const_cast<Function *>(c.header->getParent());
  SourceInvariantCache local;
  auto &facts = cache ? *cache : local;
  auto &[dt, loops] = facts.loops.get(f);
  Loop *loop = loops.getLoopFor(c.header);
  if (!loop || loop->getHeader() != c.header)
    return std::nullopt;
  DebugLoc point = loop->getStartLoc();
  if (!point || point.getInlinedAt())
    return std::nullopt;
  if (c.pointer) {
    // Object membership does not imply equality of addresses. Export only
    // exact sets, and only when every alternative has a source spelling.
    if (c.objectsOnly || !c.addresses || c.addresses->empty())
      return std::nullopt;
    const DataLayout &dl = c.header->getDataLayout();
    unsigned width = dl.getPointerSizeInBits();
    if (width != 32 && width != 64)
      return std::nullopt;
    auto pointer = variable(c.pointer, c, point.get(), width, dt, declarations,
                            facts, NameUse::Pointer);
    if (!pointer)
      return std::nullopt;
    if (auto *g = dyn_cast<GlobalVariable>(c.pointer))
      for (const Instruction &i : *c.header)
        if (auto *store = dyn_cast<StoreInst>(&i);
            store && store->getPointerOperand() == g &&
            isa<PHINode>(store->getValueOperand()))
          return std::nullopt;
    std::string expression;
    for (const Value *address : *c.addresses) {
      std::string target;
      if (isa<ConstantPointerNull>(address)) {
        target = "((void *)0)";
      } else {
        const Value *base = address;
        APInt offset(dl.getIndexSizeInBits(0), 0);
        if (auto *gep = dyn_cast<GEPOperator>(address)) {
          if (gep->getPointerAddressSpace() || !gep->accumulateConstantOffset(dl, offset))
            return std::nullopt;
          base = gep->getPointerOperand();
        }
        auto *global = dyn_cast<GlobalVariable>(base);
        if (!global || global->getAddressSpace() || !global->getValueType()->isSized())
          return std::nullopt;
        auto object = variable(global, c, point.get(), 0, dt, declarations, facts, NameUse::Object);
        if (!object)
          return std::nullopt;
        auto size = dl.getTypeAllocSize(global->getValueType());
        // Byte arithmetic stays within the C object's representation (or
        // exactly one past). Reject unknown extents and out-of-object GEPs.
        if (size.isScalable() || offset.isNegative() ||
            offset.getZExtValue() > size.getFixedValue() ||
            ir::stripTypedefs(object->declaration->getType())->getSizeInBits() !=
                size.getFixedValue() * 8)
          return std::nullopt;
        target = "((void *)&" + object->name + ")";
        if (!offset.isZero())
          target = "((void *)((unsigned char *)&" + object->name + " + " +
                   number(offset, true) + "))";
      }
      expression += (expression.empty() ? "" : " || ") +
                    ("(((void *)" + pointer->name + ") == " + target + ")");
    }
    auto *subprogram = point->getScope()->getSubprogram();
    return std::pair{ir::location(point, subprogram->getName()), expression};
  }
  if (c.allowed.empty() || c.terms.empty())
    return std::nullopt;
  unsigned width = c.allowed.front().getBitWidth();
  if (width != 8 && width != 16 && width != 32 && width != 64)
    return std::nullopt;
  if (c.modulus && (c.modulus->getBitWidth() != width || c.modulus->isZero()))
    return std::nullopt;
  auto retained = [&](const Variable &v, unsigned operandWidth) {
    if (bits)
      if (auto it = bits->low.find(v.declaration); it != bits->low.end())
        return std::min(operandWidth, it->second);
    return operandWidth;
  };
  unsigned low = width;
  std::vector<std::string> terms;
  std::optional<Variable> single;
  for (const auto &[v, coefficient] : c.terms) {
    if (isa<AllocaInst>(v) || coefficient.getBitWidth() != width)
      return std::nullopt;
    std::string term;
    if (auto *constant = dyn_cast<ConstantInt>(v)) {
      if (constant->getBitWidth() != width)
        return std::nullopt;
      term = number(constant->getValue(), true);
    } else {
      unsigned operandWidth = width;
      if (c.zeroExtendTerms) {
        Type *ty = isa<GlobalVariable>(v) ? cast<GlobalVariable>(v)->getValueType() : v->getType();
        if (!ty->isIntegerTy() || ty->getIntegerBitWidth() > width)
          return std::nullopt;
        operandWidth = ty->getIntegerBitWidth();
      }
      auto var = variable(v, c, point.get(), operandWidth, dt, declarations, facts);
      if (!var)
        return std::nullopt;
      // A factor of 2^n shifts out the top n bits of this operand.
      // For example, 2*i - j needs only the low 31 bits of a 32-bit i.
      if (c.zeroExtendTerms && retained(*var, operandWidth) != operandWidth)
        return std::nullopt;
      if (!c.zeroExtendTerms)
        low = std::min(low, retained(*var, width) + coefficient.countr_zero());
      std::string name = var->name;
      if (c.zeroExtendTerms) {
        const char *cast = operandWidth == 8 ? "unsigned char" : operandWidth == 16 ?
                           "unsigned short" : operandWidth == 32 ? "unsigned int" :
                           "unsigned long long";
        name = "((" + std::string(cast) + ")" + name + ")";
      }
      term = "((unsigned long long)" + name + ")";
      if (!c.zeroExtendTerms && !c.modulus && c.terms.size() == 1 && coefficient.isOne())
        single = var;
    }
    if (!coefficient.isOne())
      term = "(" + number(coefficient, true) + " * " + term + ")";
    terms.push_back(term);
  }
  std::string sum;
  for (const auto &term : terms)
    sum += (sum.empty() ? "" : " + ") + term;
  // Unsigned arithmetic is defined modulo 2^64. Narrowing it to the IR width
  // gives the same wrapping sum, without signed overflow or integer promotions.
  const char *cast = width == 8 ? "unsigned char" : width == 16 ? "unsigned short" :
                     width == 32 ? "unsigned int" : "unsigned long long";
  sum = "((" + std::string(cast) + ")(" + sum + "))";
  // A bound on a projected IR value need not hold for the source value.
  // A congruence modulo a power of two survives on the shared low bits.
  if (low < width) {
    if (!low || !c.modulus || !c.modulus->isPowerOf2())
      return std::nullopt;
    if (c.modulus->logBase2() > low) {
      if (c.allowed.size() != 1 || !c.allowed.front().isSingleElement() ||
          c.allowed.front().getBitWidth() != width)
        return std::nullopt;
      Candidate weaker = c;
      weaker.modulus = APInt::getOneBitSet(width, low);
      weaker.allowed = {ConstantRange(c.allowed.front().getLower().urem(*weaker.modulus))};
      return sourceInvariant(weaker, declarations, bits, cache ? cache : &local);
    }
  }
  if (c.modulus)
    sum = "(" + sum + " % " + number(*c.modulus, true) + ")";
  std::string expression;
  for (const ConstantRange &range : c.allowed) {
    if (range.getBitWidth() != width || range.isFullSet() || range.isEmptySet())
      return std::nullopt;
    std::string part;
    if (single && (single->isUnsigned ? !range.isWrappedSet() : !range.isSignWrappedSet())) {
      auto low = single->isUnsigned ? range.getUnsignedMin() : range.getSignedMin();
      auto high = single->isUnsigned ? range.getUnsignedMax() : range.getSignedMax();
      part = single->name + (low == high ? " == " : " >= ") + number(low, single->isUnsigned);
      if (low != high)
        part += " && " + single->name + " <= " + number(high, single->isUnsigned);
    } else {
      // Membership of a wrapping half-open interval is unsigned subtraction
      // followed by narrowing, then comparison with the interval's length.
      part = "((" + std::string(cast) + ")(" + sum + " - " +
             number(range.getLower(), true) + ")) < " +
             number(range.getUpper() - range.getLower(), true);
    }
    expression += (expression.empty() ? "" : " || ") + ("(" + part + ")");
  }
  if (c.ifSignedLE) {
    auto signedOperand = [&](const Value *v) -> std::optional<std::string> {
      if (!v || !v->getType()->isIntegerTy(width) ||
          (!loop->isLoopInvariant(v) &&
           !(isa<PHINode>(v) && llvm::cast<PHINode>(v)->getParent() == c.header)))
        return std::nullopt;
      if (auto *constant = dyn_cast<ConstantInt>(v))
        return number(constant->getValue(), false);
      // Global cells are range operands, not loop-invariant guard values.
      if (isa<GlobalVariable, AllocaInst>(v))
        return std::nullopt;
      auto var = variable(v, c, point.get(), width, dt, declarations, facts);
      if (!var || retained(*var, width) != width)
        return std::nullopt;
      if (!var->isUnsigned)
        return "((long long)" + var->name + ")";
      // Interpret the IR bits as signed even for an unsigned source variable.
      // Avoid implementation-defined out-of-range unsigned-to-signed casts.
      std::string x = "((unsigned long long)" + var->name + ")";
      std::string max = number(APInt::getSignedMaxValue(width), true);
      std::string mask = number(APInt::getAllOnes(width), true);
      return "(" + x + " <= " + max + " ? (long long)" + x +
             " : (-1LL - (long long)(" + mask + " - " + x + ")))";
    };
    auto left = signedOperand(c.ifSignedLE->first);
    auto right = signedOperand(c.ifSignedLE->second);
    if (!left || !right)
      return std::nullopt;
    expression = "!(" + *left + " <= " + *right + ") || (" + expression + ")";
  }
  // Linked internal functions may have LLVM suffixes absent from the C source.
  auto *subprogram = point->getScope()->getSubprogram();
  return std::pair{ir::location(point, subprogram->getName()), expression};
}

std::vector<CheckedSourceCongruence> checkedSourceCongruences(Module &module) {
  std::vector<CheckedSourceCongruence> result;
  for (Function &f : module) {
    if (f.isDeclaration())
      continue;
    SourceInvariantCache cache;
    auto &[dt, loops] = cache.loops.get(f);
    auto ordered = loops.getLoopsInPreorder();
    DenseMap<std::tuple<const DIFile *, unsigned, unsigned>, unsigned> counts;
    for (Loop *loop : ordered)
      if (auto loc = loop->getStartLoc())
        ++counts[{loc->getFile(), loc.getLine(), loc.getCol()}];
    for (Loop *loop : ordered) {
      auto point = loop->getStartLoc();
      if (!point || point.getInlinedAt())
        continue;
      // One source annotation must denote exactly one loop in this function.
      if (counts.lookup({point->getFile(), point.getLine(), point.getCol()}) != 1)
        continue;
      for (PHINode &phi : loop->getHeader()->phis()) {
        auto *type = dyn_cast<IntegerType>(phi.getType());
        if (!type)
          continue;
        unsigned width = type->getBitWidth();
        if (width != 8 && width != 16 && width != 32 && width != 64)
          continue;
        unsigned low = width - 1;
        SmallVector<APInt> entries;
        bool valid = true, backedge = false;
        for (unsigned i = 0; i < phi.getNumIncomingValues(); ++i) {
          Value *v = phi.getIncomingValue(i);
          if (!loop->contains(phi.getIncomingBlock(i))) {
            auto *constant = dyn_cast<ConstantInt>(v);
            if (!constant) {
              valid = false;
              break;
            }
            entries.push_back(constant->getValue());
            continue;
          }
          backedge = true;
          if (v == &phi)
            continue;
          auto *update = dyn_cast<BinaryOperator>(v);
          if (!update || (update->getOpcode() != Instruction::Add &&
                          update->getOpcode() != Instruction::Sub)) {
            valid = false;
            break;
          }
          auto *stride = dyn_cast<ConstantInt>(update->getOperand(1));
          Value *old = update->getOperand(0);
          if (!stride && update->getOpcode() == Instruction::Add) {
            stride = dyn_cast<ConstantInt>(old);
            old = update->getOperand(1);
          }
          if (!stride || old != &phi) {
            valid = false;
            break;
          }
          low = std::min(low, stride->getValue().countr_zero());
        }
        if (!valid || !backedge || entries.empty())
          continue;
        for (const APInt &entry : entries)
          low = std::min(low, (entry - entries.front()).countr_zero());
        if (!low)
          continue;
        APInt modulus = APInt::getOneBitSet(width, low);
        APInt residue = entries.front().urem(modulus);
        if (any_of(entries, [&](const APInt &entry) { return entry.urem(modulus) != residue; }))
          continue;
        // This is an exact proof in Z/(2^width): every incoming entry has
        // the residue, and every backedge adds or subtracts a multiple of
        // the modulus. Negation preserves the number of low zero bits.
        // Restrict source export to an exact unsigned debug binding.
        Candidate c{loop->getHeader(), {{&phi, APInt(width, 1)}},
                    {ConstantRange(residue)}, modulus};
        auto name = variable(&phi, c, point.get(), width, dt, {}, cache);
        if (!name || !name->isUnsigned)
          continue;
        if (auto source = sourceInvariant(c, {}, nullptr, &cache))
          result.push_back({loop->getHeader(), source->first, source->second});
      }
    }
  }
  return result;
}

namespace {
// Solve an unconditional equality for x in Z/(2^width). Only odd
// coefficients are units. A checked range, implication or remainder
// constraint can consume this substitution but cannot supply it.
using Sum = decltype(Candidate::terms);
std::optional<Sum> solveFor(const Candidate &eq, const Value *x) {
  if (eq.zeroExtendTerms || eq.modulus || eq.ifSignedLE || eq.condition || eq.positiveProduct ||
      eq.prefixStore || eq.witness || eq.pointer ||
      eq.allowed.size() != 1 || !eq.allowed.front().isSingleElement())
    return std::nullopt;
  APInt rhs = eq.allowed.front().getLower();
  APInt coefficient(rhs.getBitWidth(), 0);
  Sum result;
  for (const auto &[v, a] : eq.terms) {
    if (isa<GlobalVariable, AllocaInst>(v))
      return std::nullopt;
    if (v == x)
      coefficient += a;
    else
      result.emplace_back(v, -a);
  }
  if (!coefficient[0])
    return std::nullopt;
  if (!rhs.isZero())
    result.emplace_back(ConstantInt::get(x->getContext(), rhs), APInt(rhs.getBitWidth(), 1));
  APInt inverse = coefficient.multiplicativeInverse();
  for (auto &term : result)
    term.second *= inverse;
  return result;
}

bool substitute(Sum &terms, const Value *x, const Sum &replacement) {
  APInt scale(x->getType()->getIntegerBitWidth(), 0);
  llvm::erase_if(terms, [&](const auto &term) {
    if (term.first != x)
      return false;
    scale += term.second;
    return true;
  });
  if (scale.isZero())
    return false;
  for (const auto &[v, a] : replacement) {
    auto existing = llvm::find_if(terms, [v](const auto &term) { return term.first == v; });
    if (existing == terms.end())
      terms.emplace_back(v, scale * a);
    else
      existing->second += scale * a;
  }
  llvm::erase_if(terms, [](const auto &term) { return term.second.isZero(); });
  return true;
}
// Compare affine sums modulo their width, independent of term order and
// of how literal constants were grouped. Keep the first edge's rendering.
bool sameProjection(const Candidate &a, const Candidate &b) {
  if (a.header != b.header || a.allowed != b.allowed ||
      a.modulus != b.modulus || a.ifSignedLE != b.ifSignedLE ||
      a.condition != b.condition)
    return false;
  unsigned width = a.allowed.front().getBitWidth();
  APInt constant(width, 0);
  Sum difference;
  auto add = [&](const Sum &terms, bool negate) {
    for (const auto &[value, coefficient] : terms) {
      APInt scale = negate ? -coefficient : coefficient;
      if (auto *literal = dyn_cast<ConstantInt>(value)) {
        constant += scale * literal->getValue();
        continue;
      }
      auto existing = llvm::find_if(difference, [value](const auto &t) {
        return t.first == value;
      });
      if (existing == difference.end())
        difference.emplace_back(value, scale);
      else
        existing->second += scale;
    }
  };
  add(a.terms, false);
  add(b.terms, true);
  return constant.isZero() && llvm::all_of(difference, [](const auto &t) {
    return t.second.isZero();
  });
}
} // namespace

std::vector<Candidate> carriedInvariants(ArrayRef<const Candidate *> checked) {
  std::vector<Candidate> result;
  LoopCache cache;
  for (const Candidate *link : checked) {
    for (const auto &[v, coefficient] : link->terms) {
      // Each edge must identify a header snapshot whose checked facts hold
      // on that edge. Header phis are unchanged within an iteration; updated
      // body values and bypass edges are deliberately not snapshots.
      auto *copy = dyn_cast<PHINode>(v);
      if (!copy || !copy->getNumIncomingValues() || copy->getParent() == link->header)
        continue;
      auto snapshot = solveFor(*link, copy);
      if (!snapshot)
        continue;
      auto &[dt, loops] = cache.get(*const_cast<Function *>(link->header->getParent()));
      if (!dt.dominates(copy->getParent(), link->header))
        continue;
      // LCSSA often inserts a copy on each exit before the merge. Walk
      // those copy/merge phis too; every leaf must be a loop-header value.
      std::vector<std::pair<const PHINode *, const BasicBlock *>> snapshots;
      SmallPtrSet<const PHINode *, 16> active, done;
      auto collect = [&](auto &&self, const PHINode *phi) -> bool {
        // A completed copy has already contributed all of its incoming
        // edges. Revisit active nodes only to reject cycles.
        if (done.contains(phi))
          return true;
        if (!phi->getNumIncomingValues() || !active.insert(phi).second)
          return false;
        for (unsigned e = 0; e < phi->getNumIncomingValues(); ++e) {
          auto *incoming = dyn_cast<PHINode>(phi->getIncomingValue(e));
          if (!incoming)
            return false;
          auto *loop = loops.getLoopFor(incoming->getParent());
          if (loop && loop->getHeader() == incoming->getParent())
            snapshots.emplace_back(incoming, phi->getIncomingBlock(e));
          else if (!self(self, incoming))
            return false;
        }
        active.erase(phi);
        done.insert(phi);
        return true;
      };
      if (!collect(collect, copy) || snapshots.empty())
        continue;
      std::vector<Candidate> common;
      for (size_t edge = 0; edge < snapshots.size(); ++edge) {
        std::vector<Candidate> projected;
        auto [old, incomingBlock] = snapshots[edge];
        auto *prior = loops.getLoopFor(old->getParent());
        if (prior && prior->getHeader() == old->getParent() &&
            dt.dominates(old->getParent(), incomingBlock) &&
            !prior->contains(copy->getParent()) && !prior->contains(link->header)) {
          std::vector<Candidate> equations;
          for (const Candidate *eq : checked) {
            if (eq->header != old->getParent() || eq->allowed.empty() ||
                eq->allowed.front().getBitWidth() != coefficient.getBitWidth())
              continue;
            for (const auto &[value, a] : eq->terms)
              if (auto *phi = dyn_cast<PHINode>(value);
                  phi && phi != old && phi->getParent() == eq->header && solveFor(*eq, phi)) {
                equations.push_back(*eq);
                break;
              }
          }
          std::vector<Candidate> facts;
          for (const Candidate *fact : checked)
            if (fact->header == old->getParent() && !fact->positiveProduct &&
                !fact->prefixStore && !fact->witness && !fact->condition &&
                !fact->pointer && !fact->zeroExtendTerms &&
                !fact->allowed.empty() &&
                fact->allowed.front().getBitWidth() == coefficient.getBitWidth() &&
                llvm::none_of(fact->terms, [](const auto &t) {
                  return isa<GlobalVariable, AllocaInst>(t.first);
                }))
              facts.push_back(*fact);
          auto carry = [&] {
            for (const Candidate &fact : facts) {
              Sum terms = fact.terms;
              if (!substitute(terms, old, *snapshot) || terms.empty())
                continue;
              Candidate derived{link->header, std::move(terms), fact.allowed,
                                fact.modulus, fact.ifSignedLE};
              if (!llvm::is_contained(projected, derived))
                projected.push_back(std::move(derived));
            }
          };
          carry();
          // Unit-pivot Gaussian elimination over Z/(2^width). Substitute
          // into all remaining equations too, so a removed counter cannot
          // reappear through a later pivot. No division by an even value.
          for (const PHINode &phi : old->getParent()->phis()) {
            if (&phi == old || phi.getType() != old->getType())
              continue;
            for (size_t i = 0; i < equations.size(); ++i) {
              auto replacement = solveFor(equations[i], &phi);
              if (!replacement)
                continue;
              equations.erase(equations.begin() + i);
              for (Candidate &eq : equations)
                substitute(eq.terms, &phi, *replacement);
              for (Candidate &fact : facts)
                substitute(fact.terms, &phi, *replacement);
              carry();
              break;
            }
          }
        }
        if (edge == 0)
          common = std::move(projected);
        else
          llvm::erase_if(common, [&](const Candidate &c) {
            return llvm::none_of(projected, [&](const Candidate &p) {
              return sameProjection(c, p);
            });
          });
        if (common.empty())
          break;
      }
      for (Candidate &derived : common)
        if (!llvm::is_contained(result, derived))
          result.push_back(std::move(derived));
    }
  }
  return result;
}

// Select only values that can be named at this source loop. Follow globals
// through pointer initializers and callees as well as direct operands.
HeaderRanges witnessInputs(Loop &loop, const DominatorTree &dt) {
  auto *header = loop.getHeader();
  HeaderRanges ranges;
  DebugLoc point = loop.getStartLoc();
  if (!point || point.getInlinedAt())
    return ranges;
  auto include = [&](const Value *v, Type *ty) {
    if (!ty->isIntegerTy())
      return;
    unsigned w = ty->getIntegerBitWidth();
    if (w != 8 && w != 16 && w != 32 && w != 64)
      return;
    Candidate c{header, {{v, APInt(w, 1)}}, {}};
    if (findVariable(v, c, point.get(), w, dt, {}))
      ranges.try_emplace(v, ConstantRange::getEmpty(w));
  };
  for (PHINode &phi : header->phis())
    include(&phi, phi.getType());
  SmallVector<const Value *> work;
  SmallPtrSet<const Value *, 32> seen;
  for (BasicBlock *block : loop.blocks())
    for (Instruction &i : *block)
      for (Value *v : i.operands()) {
        if (v->getType()->isIntegerTy() && !isa<Constant>(v) && loop.isLoopInvariant(v))
          include(v, v->getType());
        work.push_back(v);
      }
  while (!work.empty()) {
    const Value *v = work.pop_back_val();
    if (!seen.insert(v).second)
      continue;
    if (auto *g = dyn_cast<GlobalVariable>(v); g && g->hasInitializer() && !g->isConstant()) {
      // InstCombine can sink incoming stores to the header. Then the cell
      // before that store need not be the C variable at the loop keyword.
      if (none_of(*header, [&](const Instruction &i) {
            auto *store = dyn_cast<StoreInst>(&i);
            return store && store->getPointerOperand() == g && isa<PHINode>(store->getValueOperand());
          }))
        include(g, g->getValueType());
    }
    if (auto *f = dyn_cast<Function>(v)) {
      for (const Instruction &i : instructions(f))
        work.push_back(&i);
    } else if (auto *user = dyn_cast<User>(v)) {
      for (const Value *operand : user->operands())
        work.push_back(operand);
    }
  }
  for (auto left = ranges.begin(); left != ranges.end(); ++left)
    for (auto right = std::next(left); right != ranges.end(); ++right)
      ranges.differences.push_back({left->first, right->first, {}});
  return ranges;
}

// A comparison in the body need not hold at entry, on a zero-trip exit,
// or even on every path to the comparison. Try its two regions only as
// conjectures about header values. The step also checks a global load's
// conjecture against the actual cell, even if a store preceded the load.
std::vector<Candidate> WitnessProposals::collect(const BasicBlock &header, const HeaderRanges &ranges,
                                                  bool modularOnly) {
  Function &f = *const_cast<Function *>(header.getParent());
  Loop *loop = cache.get(f).loops.getLoopFor(&header);
  std::vector<Candidate> result;
  if (!loop || loop->getHeader() != &header)
    return result;
  auto proposeOne = [&](const Value *v, ConstantRange range, std::optional<APInt> mod) {
    if (!v || range.isFullSet() || range.isEmptySet())
      return;
    if (auto *load = dyn_cast<LoadInst>(v); load && load->isSimple() && !ranges.contains(v))
      v = load->getPointerOperand();
    auto it = ranges.find(v);
    unsigned w = range.getBitWidth();
    if (it == ranges.end() || it->second.getBitWidth() != w)
      return;
    Candidate c{&header, {{v, APInt(w, 1)}}, {range}, mod};
    if (!is_contained(result, c))
      result.push_back(std::move(c));
  };
  auto propose = [&](const Value *v, ConstantRange range, std::optional<APInt> mod = {}) {
    SmallVector<const Value *, 8> pending{v};
    SmallPtrSet<const Value *, 8> seen;
    while (!pending.empty()) {
      const Value *value = pending.pop_back_val();
      if (!value || !seen.insert(value).second)
        continue;
      proposeOne(value, range, mod);
      // If next x is exactly the old y, preserving x's congruence also
      // needs a claim about y. Follow the finite copy closure, including
      // cycles. Every member is still only a checked proposal.
      auto *phi = dyn_cast<PHINode>(value);
      if (!mod || !phi || phi->getParent() != &header)
        continue;
      for (unsigned n = 0; n < phi->getNumIncomingValues(); ++n)
        if (loop->contains(phi->getIncomingBlock(n)))
          if (auto *copy = dyn_cast<PHINode>(phi->getIncomingValue(n));
              copy && copy->getParent() == &header)
            pending.push_back(copy);
    }
  };
  auto remainder = [](const Value *v) -> std::optional<APInt> {
    auto *op = dyn_cast<BinaryOperator>(v);
    if (!op)
      return {};
    auto *k = dyn_cast<ConstantInt>(op->getOperand(1));
    if (!k || k->isZero())
      return {};
    if (op->getOpcode() == Instruction::URem && !k->isOne())
      return k->getValue();
    if (op->getOpcode() == Instruction::And && k->getValue().isMask() &&
        !k->getValue().isAllOnes())
      return k->getValue() + 1;
    return {};
  };
  for (BasicBlock *block : loop->blocks())
    for (Instruction &i : *block) {
      // InstCombine also represents a parity assertion as (x & 1) ^ 1.
      if (auto mod = remainder(&i); mod && *mod == 2)
        for (unsigned bit : {0u, 1u})
          propose(i.getOperand(0), ConstantRange(APInt(mod->getBitWidth(), bit)), mod);
      auto *cmp = dyn_cast<ICmpInst>(&i);
      if (!cmp)
        continue;
      auto *k = dyn_cast<ConstantInt>(cmp->getOperand(1));
      if (!k)
        continue;
      Value *v = cmp->getOperand(0);
      auto mod = remainder(v);
      if (modularOnly && !mod)
        continue;
      if (mod)
        v = cast<BinaryOperator>(v)->getOperand(0);
      for (auto pred : {cmp->getPredicate(), cmp->getInversePredicate()}) {
        auto region = ConstantRange::makeExactICmpRegion(pred, k->getValue());
        if (mod) {
          ConstantRange residues(APInt(mod->getBitWidth(), 0), *mod);
          if (region.contains(residues))
            continue;
          // A disequality can split the residue set. In that case keep
          // the original comparison on the remainder without widening.
          if (auto exact = region.exactIntersectWith(residues))
            region = *exact;
        }
        propose(v, region, mod);
      }
    }
  if (!modularOnly) {
    for (const auto &[value, range] : ranges)
      propose(value, range);
    for (const auto &difference : ranges.differences) {
      if (difference.uninformative())
        continue;
      unsigned w = difference.width;
      Candidate c{&header, {{difference.left, APInt(w, 1)},
                           {difference.right, APInt::getAllOnes(w)}}, {}};
      difference.forEach([&](const ConstantRange &range) { c.allowed.push_back(range); });
      c.zeroExtendTerms = true;
      result.push_back(std::move(c));
    }
  }
  // The property expression may already be constant even though its source
  // recurrence was retained. Reuse the recurrence producer's congruences;
  // an observed interval cannot express parity. These are proposals for the
  // same fresh initiation/preservation replay as the comparisons above.
  if (visited.insert(&f).second)
    for (auto &c : recurrenceCandidates(f, /*additional=*/true))
      if (c.modulus)
        recurrences[c.header].push_back(std::move(c));
  for (const auto &c : recurrences[&header])
    if (llvm::all_of(c.terms, [&](const auto &term) {
          return isa<ConstantInt>(term.first) || ranges.contains(term.first);
        }) && !is_contained(result, c))
      result.push_back(c);
  return result;
}

} // namespace vereda::analysis
