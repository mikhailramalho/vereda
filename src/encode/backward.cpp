// Stage encode: propose the complement of backward-reachable errors over
// the scalar terms of one retained induction step.
#include "encode/backward.h"

using namespace llvm;
namespace vereda::encode {

// Ordered, reduced binary decision diagrams. False and true are 0 and 1.
// Number state bits first so eliminating fresh inputs only has to test
// whether a child below the state variables is satisfiable.
class Backward {
  using Op = Terms::Op;
  using Bits = SmallVector<unsigned, 8>;
  using Key = std::pair<unsigned, std::pair<unsigned, unsigned>>;
  struct Stop {};
  const Terms &terms;
  size_t remaining;
  std::vector<Decision> nodes{{~0u, 0, 0}, {~0u, 1, 1}};
  DenseMap<Key, unsigned> unique, computed;
  DenseMap<const void *, Bits> words;
  unsigned variables = 0;
  // Charge retained indices to the finite-closure space allowance. Running
  // out abandons the entire proposal, never an intermediate approximation.
  void charge(size_t n) {
    if (n > remaining)
      throw Stop{};
    remaining -= n;
  }
  unsigned make(unsigned variable, unsigned low, unsigned high) {
    if (low == high)
      return low;
    auto [pos, fresh] = unique.try_emplace(Key{variable, {low, high}}, nodes.size());
    if (fresh) {
      charge(7); // node plus its unique-table key and index
      nodes.push_back({variable, low, high});
    }
    return pos->second;
  }
  // Shannon expansion with an explicit stack. A symbolic word can have
  // many more input bits than the final projected state predicate.
  unsigned ite(unsigned test, unsigned yes, unsigned no) {
    struct Frame {
      Key key;
      unsigned split = 0, low = 0, stage = 0;
    };
    SmallVector<Frame, 16> stack;
    stack.push_back({{test, {yes, no}}});
    unsigned result = 0;
    while (!stack.empty()) {
      auto &frame = stack.back();
      auto [c, arms] = frame.key;
      auto [a, b] = arms;
      if (c < 2 || a == b)
        result = c ? a : b;
      else if (a == 1 && !b)
        result = c;
      else if (frame.stage == 2) {
        result = make(frame.split, frame.low, result);
        computed.try_emplace(frame.key, result);
      } else {
        if (!frame.stage) {
          auto cached = computed.find(frame.key);
          if (cached != computed.end()) {
            result = cached->second;
            stack.pop_back();
            continue;
          }
          charge(4); // three operands and a result
          frame.split = std::min({nodes[c].bit, nodes[a].bit, nodes[b].bit});
        } else
          frame.low = result;
        bool high = frame.stage++ != 0;
        auto branch = [&](unsigned id) {
          const auto &n = nodes[id];
          return n.bit != frame.split ? id : high ? n.high : n.low;
        };
        stack.push_back({{branch(c), {branch(a), branch(b)}}});
        continue;
      }
      stack.pop_back();
    }
    return result;
  }
  unsigned invert(unsigned a) { return ite(a, 0, 1); }
  unsigned different(unsigned a, unsigned b) { return ite(a, invert(b), b); }
  Bits fresh(Term term) {
    if (!term.isBool() && !term.isBV())
      throw Stop{};
    charge(term.width());
    Bits r;
    for (unsigned i = 0; i < term.width(); ++i)
      r.push_back(make(variables++, 0, 1));
    return r;
  }

  Bits lower(const Terms::Node &n, unsigned width) {
    const auto &a = words[n.a.id()];
    if (n.op == Op::Extract)
      return Bits(a.begin() + n.y, a.begin() + n.x + 1);
    if (n.op == Op::ZExt || n.op == Op::SExt) {
      Bits result(a);
      result.resize(width, n.op == Op::SExt ? a.back() : 0);
      return result;
    }
    Bits r;
    if (n.op == Op::Not || n.op == Op::BVNot) {
      for (auto bit : a)
        r.push_back(invert(bit));
      return r;
    }
    if (!n.b)
      throw Stop{};
    const auto &b = words[n.b.id()];
    if (n.op == Op::Shl || n.op == Op::LShr || n.op == Op::AShr) {
      auto *amount = terms.constant(n.b);
      if (!amount)
        throw Stop{};
      unsigned shift = amount->getLimitedValue(width);
      r.resize(width, n.op == Op::AShr ? a.back() : 0);
      for (unsigned i = shift; i < width; ++i)
        if (n.op == Op::Shl)
          r[i] = a[i - shift];
        else
          r[i - shift] = a[i];
      return r;
    }
    if (n.op == Op::Concat) {
      r.append(b);
      r.append(a);
      return r;
    }
    if (n.op == Op::Ite) {
      const auto &c = words[n.c.id()];
      for (unsigned i = 0; i < width; ++i)
        r.push_back(ite(a.front(), b[i], c[i]));
      return r;
    }
    if (a.size() != b.size())
      throw Stop{};
    bool signedCmp = n.op == Op::Slt || n.op == Op::Sle;
    unsigned carry = n.op == Op::Sub || n.op == Op::Eq || n.op == Op::Ule || n.op == Op::Sle;
    for (unsigned i = 0; i < a.size(); ++i) {
      unsigned x = a[i], y = b[i];
      switch (n.op) {
      case Op::And:
      case Op::BVAnd: r.push_back(ite(x, y, 0)); break;
      case Op::Or:
      case Op::BVOr: r.push_back(ite(x, 1, y)); break;
      case Op::Xor:
      case Op::BVXor: r.push_back(different(x, y)); break;
      case Op::Eq: carry = ite(different(x, y), 0, carry); break;
      case Op::Ult:
      case Op::Ule:
      case Op::Slt:
      case Op::Sle:
        carry = ite(different(x, y), signedCmp && i + 1 == a.size() ? x : y, carry);
        break;
      case Op::Sub:
      case Op::Add: {
        if (n.op == Op::Sub)
          y = invert(y);
        auto sum = different(x, y);
        r.push_back(different(sum, carry));
        carry = ite(sum, carry, x);
        break;
      }
      default: throw Stop{};
      }
    }
    return r.empty() ? Bits{carry} : r;
  }

  const Bits &word(Term root) {
    SmallVector<Term, 32> stack{root};
    while (!stack.empty()) {
      auto x = stack.back();
      if (words.contains(x.id())) {
        stack.pop_back();
        continue;
      }
      if (!x.isBV() && !x.isBool())
        throw Stop{};
      Bits value;
      if (terms.isTrue(x) || terms.isFalse(x))
        value.push_back(terms.isTrue(x));
      else if (auto *c = terms.constant(x)) {
        charge(x.width());
        for (unsigned i = 0; i < x.width(); ++i)
          value.push_back((*c)[i]);
      } else if (auto *n = terms.node(x)) {
        bool ready = true;
        for (auto child : {n->a, n->b, n->c})
          if (child && !words.contains(child.id())) {
            stack.push_back(child);
            ready = false;
          }
        if (!ready)
          continue;
        charge(x.width());
        value = lower(*n, x.width());
      } else
        value = fresh(x);
      words.try_emplace(x.id(), std::move(value));
      stack.pop_back();
    }
    return words[root.id()];
  }

  // Every child has a smaller id. Cache transformed subgraphs across
  // all predecessor expansions, including the elimination of fresh inputs.
  template <class F>
  unsigned transform(unsigned root, DenseMap<unsigned, unsigned> &memo, F combine) {
    SmallVector<unsigned, 32> stack{root};
    while (!stack.empty()) {
      auto id = stack.back();
      if (memo.contains(id)) {
        stack.pop_back();
        continue;
      }
      auto n = nodes[id];
      if (!memo.contains(n.low))
        stack.push_back(n.low);
      else if (!memo.contains(n.high))
        stack.push_back(n.high);
      else {
        charge(2); // old and new index
        auto result = combine(n.bit, memo.lookup(n.low), memo.lookup(n.high));
        memo.try_emplace(id, result);
        stack.pop_back();
      }
    }
    return memo.lookup(root);
  }

public:
  Backward(const Terms &t, size_t budget) : terms(t), remaining(budget) {}
  std::vector<Decision> run(ArrayRef<RegisterImage> registers, Term guard, Term error) try {
    for (auto [x, y, active] : registers) {
      if (!terms.leaf(x) || terms.isTrue(x) || terms.isFalse(x) || words.contains(x.id()) ||
          x.width() != y.width() || active > x.width())
        throw Stop{};
      auto row = fresh(x);
      // Use existing range proposals to remove redundant high bits.
      // The full-width step later checks this proposal from scratch.
      std::fill(row.begin() + active, row.end(), 0);
      words.try_emplace(x.id(), std::move(row));
    }
    unsigned stateBits = variables;
    DenseMap<unsigned, unsigned> projected{{0, 0}, {1, 1}}, replaced = projected;
    // With inputs last, a nonterminal input subgraph always has a
    // satisfying assignment. Keep the state decisions above it.
    auto exists = [&](unsigned root) {
      return transform(root, projected, [&](unsigned bit, unsigned a, unsigned b) {
        return bit < stateBits ? make(bit, a, b) : 1u;
      });
    };
    unsigned bad = exists(word(error).front());
    if (bad < 2)
      return {};
    auto edge = word(guard).front();
    Bits next;
    for (auto &reg : registers)
      next.append(word(reg.after));
    assert(next.size() == stateBits);
    // B = errors or exists input. (back edge and B(next(state, input))).
    // Compose before quantifying so the guard and all successor bits
    // agree on one choice of inputs.
    unsigned start = bad;
    for (;;) {
      auto composed = transform(bad, replaced, [&](unsigned bit, unsigned a, unsigned b) {
        return ite(next[bit], b, a);
      });
      auto more = exists(ite(edge, composed, 0));
      auto enlarged = ite(bad, 1, more);
      if (enlarged == bad)
        break;
      if (enlarged == 1)
        return {};
      bad = enlarged;
    }
    // A one-step property that already closes adds no new restriction.
    if (bad == start)
      return {};
    // Export only the live part of the fixed point. Flip the terminals
    // to obtain the complement as the proposed safety invariant.
    DenseMap<unsigned, unsigned> exported{{0, 1}, {1, 0}};
    std::vector<Decision> out;
    transform(bad, exported, [&](unsigned bit, unsigned low, unsigned high) {
      out.push_back({bit, low, high});
      return unsigned(out.size() + 1);
    });
    return out;
  } catch (const Stop &) {
    return {};
  }
};

std::vector<Decision> backwardInvariant(const Terms &terms, ArrayRef<RegisterImage> registers,
                                        Term guard, Term error, size_t budget) {
  return Backward(terms, budget).run(registers, guard, error);
}

} // namespace vereda::encode
