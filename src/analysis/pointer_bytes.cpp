#include "analysis/loop_cache.h"
#include "analysis/pointer_bytes.h"
#include "analysis/andersen.h"
#include "ir/callee.h"
#include <llvm/ADT/MapVector.h>
#include <llvm/IR/InstIterator.h>
#include <llvm/IR/IntrinsicInst.h>
#include <llvm/IR/Operator.h>
#include <numeric>

using namespace llvm;

namespace vereda::analysis {
namespace {

// size bytes at offset off of an object, or at off plus any multiple of
// stride when that is not zero. A null object is any object.
struct Bytes {
  const Value *object;
  int64_t off;
  uint64_t size, stride;

  bool operator==(const Bytes &o) const {
    return object == o.object && off == o.off && size == o.size && stride == o.stride;
  }
  bool overlaps(const Bytes &o) const {
    if (!object || !o.object)
      return true;
    if (object != o.object)
      return false;
    uint64_t period = std::gcd(stride, o.stride);
    int64_t apart = o.off - off;
    if (!period)
      return apart < 0 ? uint64_t(-apart) < o.size : uint64_t(apart) < size;
    int64_t rest = apart % int64_t(period);
    uint64_t after = rest < 0 ? rest + period : rest;
    return after < size || period - after < o.size;
  }
};
using Places = SmallVector<Bytes, 4>;

// Where the value of an integer read goes.
struct Uses {
  bool observed = false;
  SmallVector<const StoreInst *, 2> copies;
};

Uses follow(const Instruction &read) {
  Uses result;
  // With each value, whether another value was mixed into it: then even a
  // comparison with a constant relates the two.
  SmallVector<std::pair<const Value *, bool>, 8> work{{&read, false}};
  DenseSet<std::pair<const Value *, unsigned>> seen;
  while (!work.empty() && !result.observed) {
    auto [v, mixed] = work.pop_back_val();
    if (!seen.insert({v, mixed}).second)
      continue;
    for (const Use &use : v->uses()) {
      const User *u = use.getUser();
      if (isa<ICmpInst, BinaryOperator>(u)) {
        bool both = mixed || !isa<Constant>(u->getOperand(use.getOperandNo() ^ 1));
        if (isa<BinaryOperator>(u))
          work.push_back({u, both});
        else
          result.observed |= both;
      } else if (isa<PHINode>(u)) {
        // It may hold what an earlier iteration read.
        work.push_back({u, true});
      } else if (isa<SelectInst>(u) && use.getOperandNo() != 0) {
        work.push_back({u, mixed});
      } else if (isa<CastInst, FreezeInst, InsertValueInst, ExtractValueInst>(u)) {
        work.push_back({u, mixed});
      } else if (isa<GetElementPtrInst>(u)) {
        work.push_back({u, true});
      } else if (isa<CondBrInst, SwitchInst, SelectInst>(u)) {
        result.observed |= mixed;
      } else if (isa<LoadInst>(u)) {
        continue; // the address of a rebuilt pointer
      } else if (auto *store = dyn_cast<StoreInst>(u)) {
        if (use.getOperandNo() == 0)
          result.copies.push_back(store);
      } else if (auto *ret = dyn_cast<ReturnInst>(u)) {
        const Function *f = ret->getFunction();
        result.observed |= f->hasAddressTaken();
        for (const User *call : f->users())
          work.push_back({call, mixed});
      } else if (auto *call = dyn_cast<CallBase>(u)) {
        const Function *f = ir::calledFunction(*call);
        if (f && (f->getName().starts_with("__vereda_check_") ||
                  f->getName().starts_with("__ubsan_handle_")))
          continue;
        if (f && !f->isDeclaration() && !ir::hasLibrarySemantics(*f) && call->isArgOperand(&use) &&
            call->getArgOperandNo(&use) < f->arg_size())
          work.push_back({f->getArg(call->getArgOperandNo(&use)), mixed});
        else
          result.observed = true;
      } else {
        result.observed = true;
      }
    }
  }
  return result;
}

class Search {
  const DataLayout &dl;
  const PointsTo &points;
  SmallVector<Bytes, 16> pointers;

public:
  Search(const Function &entry, ModuleAnalyses &analyses)
      : dl(entry.getDataLayout()), points(analyses.pointsTo(entry, false)) {}

  // The bytes an access of size at p may touch; size 0 is unknown.
  Places places(const Value *p, uint64_t size) const {
    // Steps through an array keep a field's place in its element.
    uint64_t stride = size ? 0 : 1;
    APInt off(dl.getIndexTypeSizeInBits(p->getType()), 0);
    const Value *base = p;
    while (true) {
      if (auto exact = points.exactTargets(base)) {
        Places result;
        for (auto [object, at] : *exact)
          if (object)
            result.push_back({object, int64_t(at) + off.getSExtValue(), std::max<uint64_t>(size, 1), stride});
        return result;
      }
      auto *gep = dyn_cast<GEPOperator>(base);
      if (!gep)
        break;
      SmallMapVector<Value *, APInt, 4> variable;
      if (!gep->collectOffset(dl, off.getBitWidth(), variable, off))
        break;
      for (auto &[index, scale] : variable)
        stride = std::gcd(stride, scale.abs().getZExtValue());
      base = gep->getPointerOperand();
    }
    auto known = points.targets(p);
    if (!known.complete)
      return {{nullptr, 0, 1, 1}};
    Places result;
    for (const Value *object : known.objects)
      result.push_back({object, 0, 1, 1});
    return result;
  }

  bool mark(const Bytes &b) {
    if (pointers.size() > 4096 || is_contained(pointers, b))
      return false;
    // Copies back and forth between shifted places could go on a long time.
    pointers.push_back(pointers.size() < 4096 ? b : Bytes{nullptr, 0, 1, 1});
    return true;
  }
  bool holdsPointer(const Bytes &b) const {
    return any_of(pointers, [&](const Bytes &p) { return p.overlaps(b); });
  }
  bool holdsPointer(const Value *p, uint64_t size) const {
    return any_of(places(p, size), [&](const Bytes &b) { return holdsPointer(b); });
  }
  // Only a heap block's address is ever another block's too.
  bool mayPointToHeap(const Value *p) const {
    auto known = points.targets(p);
    return !known.complete || any_of(known.objects, [](const Value *o) { return isa<CallBase>(o); });
  }
  void store(const Value *to, uint64_t size) {
    for (const Bytes &b : places(to, size))
      mark(b);
  }
  // Marks what a copy of size bytes writes of pointers. True if that is new.
  bool copy(const Value *to, const Value *from, uint64_t size) {
    bool changed = false;
    Places targets = places(to, size);
    for (const Bytes &source : places(from, size))
      for (size_t i = 0, e = pointers.size(); i < e; ++i) {
        Bytes p = pointers[i];
        if (!p.overlaps(source))
          continue;
        for (Bytes target : targets) {
          if (p.object && source.object && !p.stride && !source.stride && target.object) {
            target.off += p.off - source.off;
            target.size = p.size;
          }
          changed |= mark(target);
        }
      }
    return changed;
  }
};

} // namespace

bool observesPointerBytes(const Function &entry, ModuleAnalyses &analyses) {
  const Module &m = *entry.getParent();
  const DataLayout &dl = m.getDataLayout();
  if (none_of(m, [](const Function &f) {
        return !f.use_empty() && is_contained<StringRef>({"free", "realloc"}, ir::libraryName(f));
      }))
    return false;

  struct Copy {
    const Value *to, *from;
    uint64_t size;
  };
  SmallVector<Copy, 16> observed, copies; // observed ones have no target
  SmallVector<const StoreInst *, 16> stores;
  auto constantSize = [](const Value *v) {
    auto *c = dyn_cast<ConstantInt>(v);
    return c ? c->getValue().getLimitedValue() : 0;
  };
  for (const Function &f : m) {
    if (f.isDeclaration() || ir::hasLibrarySemantics(f))
      continue;
    for (const Instruction &i : instructions(f)) {
      if (auto *store = dyn_cast<StoreInst>(&i)) {
        if (store->getValueOperand()->getType()->isPtrOrPtrVectorTy())
          stores.push_back(store);
      } else if (auto *load = dyn_cast<LoadInst>(&i); load && load->getType()->isIntOrIntVectorTy()) {
        uint64_t size = dl.getTypeStoreSize(load->getType()).getKnownMinValue();
        Uses uses = follow(*load);
        if (uses.observed)
          observed.push_back({nullptr, load->getPointerOperand(), size});
        for (const StoreInst *to : uses.copies)
          copies.push_back({to->getPointerOperand(), load->getPointerOperand(), size});
      } else if (isa<AtomicRMWInst, AtomicCmpXchgInst>(i)) {
        if (i.getOperand(1)->getType()->isIntegerTy())
          observed.push_back({nullptr, i.getOperand(0),
                              dl.getTypeStoreSize(i.getOperand(1)->getType()).getFixedValue()});
      } else if (auto *call = dyn_cast<CallBase>(&i)) {
        const Function *callee = ir::calledFunction(*call);
        StringRef name = callee ? ir::libraryName(*callee) : "";
        if (isa<MemTransferInst>(call) || name == "memcpy" || name == "memmove") {
          if (call->arg_size() >= 3)
            copies.push_back({call->getArgOperand(0), call->getArgOperand(1),
                              constantSize(call->getArgOperand(2))});
        } else if (is_contained<StringRef>({"memcmp", "bcmp", "strcmp", "strncmp"}, name)) {
          for (unsigned arg : {0u, 1u})
            if (arg < call->arg_size() && call->getArgOperand(arg)->getType()->isPointerTy())
              observed.push_back({nullptr, call->getArgOperand(arg),
                                  call->arg_size() >= 3 ? constantSize(call->getArgOperand(2)) : 0});
        }
      }
    }
  }
  if (observed.empty() || stores.empty())
    return false;

  Search search(entry, analyses);
  for (const StoreInst *s : stores)
    if (search.mayPointToHeap(s->getValueOperand()))
      search.store(s->getPointerOperand(),
                   dl.getTypeStoreSize(s->getValueOperand()->getType()).getKnownMinValue());
  for (bool changed = true; changed;) {
    changed = false;
    for (const Copy &c : copies)
      changed |= search.copy(c.to, c.from, c.size);
  }
  return any_of(observed, [&](const Copy &c) { return search.holdsPointer(c.from, c.size); });
}

} // namespace vereda::analysis
