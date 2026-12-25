// Stage encode: IC3 clause proposals for a failed one-step induction query.
#include "encode/pdr.h"

#ifdef VEREDA_CADICAL
#include "encode/cadical.h"
#include <algorithm>
#include <atomic>
#include <bit>
#include <climits>
#include <cstdlib>
#include <llvm/IR/Constants.h>
#include <system_error>
#include <thread>

namespace vereda::encode {
using namespace llvm;

namespace {
using Cube = std::vector<int>;
struct Stop {};
// Each state coordinate tests whether a register slice is nonzero. A signed
// coordinate number gives its polarity. Solver literals live in a separate
// number space and can differ between a header and its back edge.
struct Atom {
  const PHINode *phi;
  unsigned low, high;
  bool initial;
  int before, after;
  size_t activity = 0;
};
} // namespace

// Lower exactly the scalar DAGs needed for proposing clauses. A fresh input
// for an unknown leaf forgets constraints, which may lose a proposal. This
// solver never authorizes a verdict. Terms and LLVM stay on the main thread.
struct PdrCircuit {
  using Bits = std::vector<int>;
  std::unique_ptr<CCaDiCaL, decltype(&ccadical_release)> solver{ccadical_init(), ccadical_release};
  int vars = 1;
  DenseMap<const void *, Bits> memo;

  PdrCircuit() {
    if (!solver)
      throw Stop{};
    emit({1});
  }
  int var() {
    if (vars == INT_MAX)
      throw Stop{};
    return ++vars;
  }
  void emit(ArrayRef<int> c) {
    for (int d : c)
      ccadical_add(solver.get(), d);
    ccadical_add(solver.get(), 0);
  }
  int land(int x, int y) {
    if (x == y || y == 1)
      return x;
    if (x == 1)
      return y;
    if (x == -1 || y == -1 || x == -y)
      return -1;
    int r = var();
    emit({x, -r});
    emit({y, -r});
    emit({-x, -y, r});
    return r;
  }
  int lor(int x, int y) { return -land(-x, -y); }
  int mux(int x, int y, int z) {
    if (x == 1 || y == z)
      return y;
    if (x == -1)
      return z;
    if (y == 1)
      return lor(x, z);
    if (y == -1)
      return land(-x, z);
    if (z == 1)
      return lor(-x, y);
    if (z == -1)
      return land(x, y);
    int r = var();
    emit({-x, -y, r});
    emit({-x, y, -r});
    emit({x, -z, r});
    emit({x, z, -r});
    return r;
  }
  int lx(int x, int y) { return mux(x, -y, y); }

  Bits lower(const Terms::Node &n, unsigned w) {
    auto child = [&](Term t) -> ArrayRef<int> {
      return t ? ArrayRef<int>(memo.find(t.id())->second) : ArrayRef<int>();
    };
    auto x = child(n.a), y = child(n.b), z = child(n.c);
    using Op = Terms::Op;
    if (n.op == Op::Eq) {
      int r = 1;
      for (unsigned i = 0; i < x.size(); ++i)
        r = land(r, -lx(x[i], y[i]));
      return {r};
    }
    if (n.op == Op::Ult || n.op == Op::Ule || n.op == Op::Slt || n.op == Op::Sle) {
      int r = (n.op == Op::Ule || n.op == Op::Sle) ? 1 : -1;
      for (unsigned i = 0; i < x.size(); i++) {
        bool sign = i + 1 == x.size() && (n.op == Op::Slt || n.op == Op::Sle);
        r = mux(lx(x[i], y[i]), sign ? -y[i] : y[i], r);
      }
      return {r};
    }
    Bits result;
    int carry = (n.op == Op::Sub) ? 1 : -1;
    for (unsigned i = 0; i < w; i++) {
      int r;
      switch (n.op) {
      case Op::BVAnd:
      case Op::And:
        r = land(x[i], y[i]);
        break;
      case Op::BVOr:
      case Op::Or:
        r = lor(x[i], y[i]);
        break;
      case Op::BVXor:
      case Op::Xor:
        r = lx(x[i], y[i]);
        break;
      case Op::BVNot:
      case Op::Not:
        r = -x[i];
        break;
      case Op::Ite:
        r = mux(x[0], y[i], z[i]);
        break;
      case Op::Concat:
        r = i < y.size() ? y[i] : x[i - y.size()];
        break;
      case Op::ZExt:
        r = i < x.size() ? x[i] : -1;
        break;
      case Op::SExt:
        r = i < x.size() ? x[i] : x.back();
        break;
      case Op::Extract:
        r = x[i + n.y];
        break;
      case Op::Add:
      case Op::Sub: {
        int b = n.op == Op::Add ? y[i] : -y[i];
        int sum = lx(x[i], b);
        r = lx(sum, carry);
        carry = mux(sum, carry, x[i]);
        break;
      }
      default:
        throw Stop{};
      }
      result.push_back(r);
    }
    return result;
  }

  int predicate(Terms &t, Term root) {
    SmallVector<Term> stack{root};
    while (!stack.empty()) {
      Term e = stack.back();
      if (memo.contains(e.id())) {
        stack.pop_back();
        continue;
      }
      if (!e.isBV() && !e.isBool())
        throw Stop{};
      Bits result;
      if (t.isTrue(e) || t.isFalse(e))
        result.push_back(t.isTrue(e) ? 1 : -1);
      else if (auto *k = t.constant(e)) {
        for (unsigned i = 0; i < e.width(); i++)
          result.push_back((*k)[i] ? 1 : -1);
      } else if (auto *n = t.node(e)) {
        for (auto op : {n->c, n->b, n->a})
          if (op && !memo.contains(op.id()))
            stack.push_back(op);
        if (stack.back() != e)
          continue;
        using Op = Terms::Op;
        if (n->op == Op::Shl || n->op == Op::LShr || n->op == Op::AShr) {
          auto *amount = t.constant(n->b);
          if (!amount)
            throw Stop{};
          auto &a = memo.find(n->a.id())->second;
          unsigned width = e.width(), shift = amount->getLimitedValue(width);
          for (unsigned i = 0; i < width; ++i) {
            if (n->op == Op::Shl)
              result.push_back(i >= shift ? a[i - shift] : -1);
            else if (i < width - shift)
              result.push_back(a[i + shift]);
            else
              result.push_back(n->op == Op::AShr ? a.back() : -1);
          }
        } else
          result = lower(*n, e.width());
      } else {
        for (unsigned i = 0; i < e.width(); i++)
          result.push_back(var());
      }
      stack.pop_back();
      memo.try_emplace(e.id(), std::move(result));
    }
    return memo.find(root.id())->second.front();
  }
};

struct PDR::Worker {
  std::stop_token cancel;
  PdrCircuit s;
  std::vector<Atom> bits, fixed;
  std::vector<int> active;
  std::vector<std::vector<Cube>> buckets;
  int edge, bad;
  const BasicBlock *header;
  std::atomic<size_t> level = 0;
  // Last field so stop and join precede destruction of the private solver.
  std::jthread worker;

  void check() const {
    if (cancel.stop_requested())
      throw Stop{};
  }
  bool value(int lit) {
    int x = ccadical_val(s.solver.get(), lit);
    if (!x)
      throw Stop{};
    return x == lit;
  }
  bool query(ArrayRef<int> assumptions, Cube *model = nullptr) {
    check();
    for (auto lit : assumptions)
      ccadical_assume(s.solver.get(), lit);
    int status = ccadical_solve(s.solver.get());
    if (status == 20)
      return false;
    if (status != 10)
      throw Stop{};
    if (model) {
      model->clear();
      for (size_t i = 0; i < bits.size(); ++i) {
        int idx = i + 1;
        model->push_back(value(bits[i].before) ? idx : -idx);
      }
      std::sort(model->begin(), model->end());
    }
    return true;
  }

  // Eliminate bits fixed at entry and preserved together. Add them back
  // into the final candidate so induction checks these too.
  void constants() {
    std::vector<bool> selected(bits.size(), true);
    for (;;) {
      Cube assumptions{edge};
      int some = 0;
      for (size_t i = 0; i < bits.size(); ++i)
        if (selected[i]) {
          const auto &b = bits[i];
          assumptions.push_back(b.initial ? b.before : -b.before);
          int neg = b.initial ? -b.after : b.after;
          some = some ? s.lor(some, neg) : neg;
        }
      if (!some)
        break;
      assumptions.push_back(some);
      if (!query(assumptions))
        break;
      bool any = false;
      for (size_t i = 0; i < bits.size(); ++i)
        if (selected[i] && value(bits[i].after) != bits[i].initial) {
          selected[i] = false;
          any = true;
        }
      if (!any)
        throw Stop{};
    }
    unsigned n = 0;
    for (unsigned i = 0; i < bits.size(); ++i)
      if (!selected[i])
        bits[n++] = bits[i];
      else
        fixed.push_back(bits[i]);
    bits.resize(n);
    std::reverse(fixed.begin(), fixed.end());
    for (const auto &b : fixed)
      s.emit({b.initial ? b.before : -b.before});
  }

  // A frame implies every later frame. Bucket i holds clauses blocked
  // through frame i, so one assumption activates the entire suffix.
  void frame() {
    int on = s.var();
    if (!active.empty())
      s.emit({-active.back(), on});
    active.push_back(on);
    buckets.emplace_back();
  }
  Atom &atom(int lit) { return bits[std::abs(lit) - 1]; }
  bool initial(const Cube &c) {
    return llvm::all_of(c, [&](int lit) { return atom(lit).initial == (lit > 0); });
  }
  // Is there a transition from F_i outside this cube into it?
  // constrain is a single-query clause. A learned clause below persists.
  bool predecessor(size_t i, const Cube &c, Cube *model = nullptr) {
    Cube assumptions{active[i], edge};
    for (int lit : c) {
      const auto &a = atom(lit);
      ccadical_constrain(s.solver.get(), lit > 0 ? -a.before : a.before);
      assumptions.push_back(lit > 0 ? a.after : -a.after);
    }
    ccadical_constrain(s.solver.get(), 0);
    return query(assumptions, model);
  }
  // Greedily delete literals, retaining exclusion of the entry and
  // relative inductiveness. Try less frequently used bits first.
  void reduce(size_t i, Cube &c) {
    Cube order(c);
    std::stable_sort(order.begin(), order.end(),
                     [&](int a, int b) { return atom(a).activity < atom(b).activity; });
    for (int lit : order) {
      Cube sub(c);
      std::erase(sub, lit);
      if (!initial(sub) && !predecessor(i, sub))
        c = std::move(sub);
    }
  }
  void learn(size_t i, const Cube &c) {
    for (auto lit : c)
      ++atom(lit).activity;
    for (size_t j = 1; j <= i; j++)
      std::erase_if(buckets[j], [&](const Cube &d) {
        check();
        return std::includes(d.begin(), d.end(), c.begin(), c.end());
      });
    buckets[i].push_back(c);
    std::vector<int> ls{-active[i]};
    for (auto lit : c)
      ls.push_back(lit > 0 ? -atom(lit).before : atom(lit).before);
    s.emit(ls);
  }

  // Work backwards from an error in the frontier frame. Hitting the
  // initial state abandons the proposal, never a concrete counterexample.
  bool block(size_t level, Cube seed) {
    std::vector<Cube> todo;
    todo.push_back(std::move(seed));
    while (!todo.empty()) {
      size_t i = level + 1 - todo.size();
      Cube &c = todo.back();
      if (!i || initial(c))
        return false;
      Cube parent;
      if (predecessor(i - 1, c, &parent)) {
        todo.push_back(std::move(parent));
        continue;
      }
      reduce(i - 1, c);
      while (i < level && !predecessor(i, c))
        ++i;
      learn(i, c);
      todo.pop_back();
    }
    return true;
  }
  size_t search() {
    constants();
    frame();
    for (size_t i = 0; i < bits.size(); ++i)
      s.emit({-active[0], bits[i].initial ? bits[i].before : -bits[i].before});
    for (;;) {
      frame();
      size_t k = active.size() - 1;

      Cube seed;
      while (query({active[k], bad}, &seed))
        if (!block(k, std::move(seed)))
          return 0;
      for (size_t i = 1; i < k; ++i) {
        auto list = buckets[i];
        for (const Cube &c : list) {
          if (!predecessor(i, c))
            learn(i + 1, c);
        }
        // F_i and F_(i+1) coincide. Export their common conjunction.
        if (buckets[i].empty())
          return i + 1;
      }
    }
  }
  void add(Terms &t, const Register &r, unsigned lo, unsigned hi) {
    auto predicate = [&](Term e) {
      if (e.isBool())
        return e;
      auto slice = t.extract(e, hi, lo);
      return t.lnot(t.eq(slice, t.bv(0, slice.width())));
    };
    int before = s.predicate(t, predicate(r.before));
    int after = s.predicate(t, predicate(r.after));
    bool initial = !r.initial.extractBits(hi - lo + 1, lo).isZero();
    if (bits.size() == INT_MAX - 1)
      throw Stop{};
    bits.push_back({r.phi, lo, hi, initial, before, after});
  }

  Worker(Terms &t, const BasicBlock *header, ArrayRef<Register> registers, Term backedge,
         Term failure)
      : header(header) {
    edge = s.predicate(t, backedge);
    bad = s.predicate(t, failure);
    for (const auto &r : registers) {
      if ((!r.before.isBool() && !r.before.isBV()) || (!r.after.isBool() && !r.after.isBV()))
        throw Stop{};
      unsigned width = r.before.width();
      if (r.initial.getBitWidth() != width || r.after.width() != width ||
          !r.phi->getType()->isIntegerTy(width))
        throw Stop{};
      // Treat the upper bits of a bounded image as a single zero test.
      unsigned used = width;
      if (auto b = t.range(r.after))
        used = std::max((unsigned)std::bit_width(b->hi), r.initial.getActiveBits());
      for (unsigned j = 0; j < used; ++j)
        add(t, r, j, j);
      if (used < width)
        add(t, r, used, width - 1);
    }
    s.memo.clear();
    worker = std::jthread([this](std::stop_token token) {
      cancel = token;
      ccadical_set_terminate(s.solver.get(), &cancel, [](void *ctx) -> int {
        return static_cast<std::stop_token *>(ctx)->stop_requested();
      });
      try {
        level = search();
      } catch (const Stop &) {
        // No proposal on cancellation or an incomplete query.
      }
    });
  }

  // Rebuild one jointly checked invariant, on the owning LLVM thread.
  std::optional<analysis::Candidate> invariant(size_t frame) {
    using namespace analysis;
    auto expr = std::make_shared<WitnessExpression>();
    expr->origin = "property-directed clauses";
    auto owned = expr->ownedInstructions = std::make_shared<ProposalInstructions>();
    auto make = [&](Instruction *i) {
      owned->values.push_back(i);
      expr->instructions.push_back(i);
      return i;
    };
    DenseMap<const PHINode *, Argument *> inputs;
    std::map<int, Value *> cache;
    Value *result = nullptr;

    for (auto &f : fixed) {
      bits.push_back(f);
      int index = bits.size();
      buckets.back().push_back({f.initial ? -index : index});
    }
    for (size_t i = frame; i < buckets.size(); i++)
      for (const Cube &c : buckets[i]) {
        Value *clause = nullptr;
        for (int lit : c) {
          auto &pred = cache[lit];
          if (!pred) {
            auto &a = atom(lit);
            auto &operand = inputs[a.phi];
            if (!operand) {
              auto arg = std::make_shared<Argument>(a.phi->getType());
              operand = arg.get();
              owned->inputs.push_back(arg);
              expr->inputs.emplace_back(operand, a.phi);
            }
            auto type = operand->getType();
            auto *masked = make(BinaryOperator::CreateAnd(
                operand, ConstantInt::get(type, APInt::getBitsSet(type->getIntegerBitWidth(), a.low,
                                                                  a.high + 1))));
            pred = make(new ICmpInst(lit > 0 ? ICmpInst::ICMP_EQ : ICmpInst::ICMP_NE, masked,
                                     ConstantInt::get(type, 0)));
          }
          clause = clause ? make(BinaryOperator::CreateOr(clause, pred)) : pred;
        }
        result = result ? make(BinaryOperator::CreateAnd(result, clause)) : clause;
      }
    if (!result)
      return {};
    expr->result = result;
    Candidate c{header, {}, {}};
    c.witness = std::move(expr);
    return c;
  }
};

PDR::PDR() = default;
PDR::~PDR() = default;
void PDR::start(Terms &t, const BasicBlock *header, ArrayRef<Register> registers, Term backedge,
                Term failure) {
  try {
    work = std::make_unique<Worker>(t, header, registers, backedge, failure);
  } catch (const Stop &) {
  } catch (const std::system_error &) {
    // A failed thread launch leaves ordinary induction available.
  }
}
std::optional<analysis::Candidate> PDR::take() {
  if (!work || !work->level)
    return {};
  auto ready = std::move(work);
  ready->worker.join();
  return ready->invariant(ready->level);
}
} // namespace vereda::encode
#else
namespace vereda::encode {
struct PDR::Worker {};
PDR::PDR() = default;
PDR::~PDR() = default;
void PDR::start(Terms &, const llvm::BasicBlock *, llvm::ArrayRef<Register>, Term, Term) {}
std::optional<analysis::Candidate> PDR::take() { return {}; }
} // namespace vereda::encode
#endif
