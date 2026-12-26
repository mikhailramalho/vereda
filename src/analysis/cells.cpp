#include "analysis/cells.h"
#include "ir/callee.h"
#include <llvm/ADT/DenseMap.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/Sequence.h>
#include <llvm/ADT/SmallPtrSet.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/Instructions.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Operator.h>
#include <map>
#include <optional>

using namespace llvm;

namespace vereda::analysis {

Constant *initialField(GlobalVariable &global, uint64_t offset, Type *type) {
  const DataLayout &dl = global.getDataLayout();
  Constant *value = global.getInitializer();
  while (value && value->getType() != type) {
    Type *t = value->getType();
    if (auto *s = dyn_cast<StructType>(t)) {
      const StructLayout *layout = dl.getStructLayout(s);
      if (offset >= layout->getSizeInBytes())
        return nullptr;
      unsigned i = layout->getElementContainingOffset(offset);
      offset -= layout->getElementOffset(i);
      value = value->getAggregateElement(i);
    } else if (auto *a = dyn_cast<ArrayType>(t)) {
      uint64_t bytes = dl.getTypeAllocSize(a->getElementType());
      if (!bytes || offset / bytes >= a->getNumElements())
        return nullptr;
      value = value->getAggregateElement(unsigned(offset / bytes));
      offset %= bytes;
    } else
      return nullptr;
  }
  return offset ? nullptr : value;
}


// Follows every use of the object's address. It must reach only simple loads
// and stores, so nothing else has the address. A load at a variable offset
// changes nothing; a store there may change any cell.
static void addCells(GlobalVariable &g, std::vector<Cell> &out) {
  const DataLayout &dl = g.getDataLayout();
  TypeSize size = dl.getTypeAllocSize(g.getValueType());
  if (size.isScalable())
    return;
  using Extent = std::pair<uint64_t, Type *>;
  std::map<std::pair<uint64_t, unsigned>, Cell> cells;
  DenseMap<uint64_t, Extent> written; // by byte; no type if stores overlap
  SmallVector<std::pair<uint64_t, StoreInst *>> stores;
  SmallVector<std::pair<Value *, std::optional<uint64_t>>> work{{&g, 0}};
  while (!work.empty()) {
    auto [address, offset] = work.pop_back_val();
    // Whether the access is at a known place in the object.
    auto inside = [&, offset = offset](Type *type) {
      TypeSize bytes = dl.getTypeStoreSize(type);
      return offset && !bytes.isScalable() && *offset <= size && bytes <= size - *offset;
    };
    for (Use &use : address->uses()) {
      User *user = use.getUser();
      if (auto *gep = dyn_cast<GEPOperator>(user); gep && gep->getType()->isPointerTy()) {
        APInt step(dl.getIndexSizeInBits(0), 0);
        std::optional<uint64_t> to;
        if (offset && gep->accumulateConstantOffset(dl, step))
          to = *offset + step.getSExtValue();
        work.push_back({gep, to});
      } else if (auto *load = dyn_cast<LoadInst>(user); load && load->isSimple()) {
        auto *type = dyn_cast<IntegerType>(load->getType());
        if (!type || type->getBitWidth() % 8 || !inside(type))
          continue;
        auto [it, fresh] = cells.try_emplace({*offset, type->getBitWidth()});
        if (fresh) {
          Constant *initial = initialField(g, *offset, type);
          it->second = {&g, *offset, type, initial ? initial : UndefValue::get(type), {}, {}};
        }
        it->second.loads.push_back(load);
      } else if (auto *store = dyn_cast<StoreInst>(user);
                 store && store->isSimple() &&
                 use.getOperandNo() == StoreInst::getPointerOperandIndex() &&
                 // A summarized model can also update its own globals directly.
                 !store->getFunction()->getMetadata("vereda.linked.model")) {
        Type *type = store->getValueOperand()->getType();
        if (!inside(type))
          return;
        Extent extent{*offset, type};
        for (uint64_t n = 0; n < dl.getTypeStoreSize(type); ++n)
          if (auto [it, fresh] = written.try_emplace(*offset + n, extent);
              !fresh && it->second != extent)
            it->second.second = nullptr;
        stores.push_back({*offset, store});
      } else
        return;
    }
  }
  for (auto [offset, store] : stores)
    if (auto *type = dyn_cast<IntegerType>(store->getValueOperand()->getType()))
      if (auto it = cells.find({offset, type->getBitWidth()}); it != cells.end())
        it->second.stores.push_back(store);
  for (auto &[at, cell] : cells) {
    // Any other store to one of the bytes changes part of the cell.
    bool whole = all_of(seq(cell.offset, cell.offset + at.second / 8), [&](uint64_t byte) {
      auto it = written.find(byte);
      return it == written.end() || it->second == Extent{cell.offset, cell.type};
    });
    if (whole)
      out.push_back(std::move(cell));
  }
}

bool isPrivateGlobalCandidate(const GlobalVariable &g) {
  // Model state has implicit uses that need not be operands.
  return g.hasDefinitiveInitializer() && !g.getAddressSpace() && !g.isThreadLocal() &&
         !g.getName().starts_with("__vereda_");
}

std::vector<Cell> privateCells(Module &m) {
  // Assembly may write what it names.
  SmallPtrSet<const GlobalVariable *, 8> named;
  for (Function &f : m)
    for (Instruction &i : instructions(f))
      if (auto *call = dyn_cast<CallBase>(&i); call && call->isInlineAsm())
        named.insert_range(ir::asmMutableGlobals(*call));
  for (const auto &fragment : m.getModuleInlineAsm()) {
    SmallVector<StringRef, 8> names;
    ir::asmNames(fragment.Asm, names);
    for (StringRef name : names)
      if (auto *g = dyn_cast_or_null<GlobalVariable>(ir::asmSymbol(m, name)))
        named.insert(g);
  }
  std::vector<Cell> cells;
  for (GlobalVariable &g : m.globals())
    if (isPrivateGlobalCandidate(g) && !named.contains(&g))
      addCells(g, cells);
  return cells;
}

} // namespace vereda::analysis
