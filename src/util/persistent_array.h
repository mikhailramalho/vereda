// Stage util: a persistent fixed-size array backed by a balanced binary tree.
// Copying an array copies one pointer, and set() rebuilds only the O(log n)
// path to the modified index (updating in place while nodes are unshared).
// Equality, allOf(), and idempotent combine() skip identical subtrees in O(1),
// so states that differ at a few indices share structure and merge in O(k log n).
#pragma once
#include <cassert>
#include <cstdint>
#include <utility>

namespace vereda::util {

template <class V> class PersistentArray {
public:
  PersistentArray() = default;

  template <class F> static PersistentArray build(uint32_t n, F &&init) {
    PersistentArray out;
    out.count = n;
    if (n > 0)
      out.root = buildNode(0, n, init);
    return out;
  }

  uint32_t size() const { return count; }
  bool empty() const { return count == 0; }
  bool same(const PersistentArray &o) const { return count == o.count && root == o.root; }

  const V &get(uint32_t idx) const {
    assert(idx < count);
    uint32_t lo = 0, hi = count;
    const Node *n = root.get();
    while (lo + 1 < hi) {
      const Branch *b = asBranch(n);
      uint32_t mid = lo + (hi - lo) / 2;
      if (idx < mid) {
        n = b->left.get();
        hi = mid;
      } else {
        n = b->right.get();
        lo = mid;
      }
    }
    return asLeaf(n)->value;
  }

  void set(uint32_t idx, const V &val) {
    assert(idx < count);
    setIn(root, 0, count, idx, val);
  }

  bool operator==(const PersistentArray &o) const {
    if (count != o.count)
      return false;
    return equalNodes(root.get(), o.root.get(), 0, count);
  }

  // True iff pred(this->get(i), o.get(i)) holds for every i. Assumes pred is
  // reflexive (pred(x, x) is true), so identical subtrees succeed in O(1).
  template <class Pred> bool allOf(const PersistentArray &o, Pred &&pred) const {
    if (count != o.count)
      return false;
    return allOfNodes(root.get(), o.root.get(), 0, count, pred);
  }

  // Pointwise combination f(i, a.get(i), b.get(i)) over two arrays of the same
  // size. Assumes f is idempotent (f(i, x, x) == x), so identical subtrees are
  // reused in O(1) and unchanged results preserve pointer identity.
  template <class F>
  static PersistentArray combine(const PersistentArray &a, const PersistentArray &b, F &&f) {
    PersistentArray out;
    assert(a.count == b.count);
    out.count = a.count;
    if (a.count > 0)
      out.root = combineNodes(a.root, b.root, 0, a.count, f);
    return out;
  }

  // a with the entries from..to-1 of b. Whole subtrees of either are shared.
  static PersistentArray splice(const PersistentArray &a, const PersistentArray &b, uint32_t from,
                                uint32_t to) {
    assert(a.count == b.count);
    PersistentArray out = a;
    if (from < to)
      out.root = spliceNodes(a.root, b.root, 0, a.count, from, to);
    return out;
  }

  template <class F> void forEach(F &&f) const {
    if (count > 0)
      eachNode(root.get(), 0, count, f);
  }

private:
  // Non-atomic intrusive refcounts: Vereda's analyses run on one thread.
  struct Node {
    mutable uint32_t refs = 1;
    bool branch;
    explicit Node(bool branch) : branch(branch) {}
  };
  struct Leaf;
  struct Branch;

  class Ptr {
  public:
    Ptr() = default;
    explicit Ptr(const Node *p) : p(p) {}
    Ptr(const Ptr &o) : p(o.p) {
      if (p)
        ++p->refs;
    }
    Ptr(Ptr &&o) noexcept : p(o.p) { o.p = nullptr; }
    Ptr &operator=(const Ptr &o) {
      if (p != o.p) {
        if (o.p)
          ++o.p->refs;
        release();
        p = o.p;
      }
      return *this;
    }
    Ptr &operator=(Ptr &&o) noexcept {
      if (this != &o) {
        release();
        p = o.p;
        o.p = nullptr;
      }
      return *this;
    }
    ~Ptr() { release(); }
    const Node *get() const { return p; }
    bool operator==(const Ptr &o) const { return p == o.p; }

  private:
    void release() {
      if (p && --p->refs == 0)
        destroy(p);
    }
    const Node *p = nullptr;
  };

  struct Leaf : Node {
    V value;
    explicit Leaf(V v) : Node(false), value(std::move(v)) {}
  };
  struct Branch : Node {
    Ptr left, right;
    Branch(Ptr l, Ptr r) : Node(true), left(std::move(l)), right(std::move(r)) {}
  };

  static const Leaf *asLeaf(const Node *n) { return static_cast<const Leaf *>(n); }
  static const Branch *asBranch(const Node *n) { return static_cast<const Branch *>(n); }
  static void destroy(const Node *n) {
    if (n->branch)
      delete asBranch(n);
    else
      delete asLeaf(n);
  }
  static Ptr makeLeaf(V v) { return Ptr(new Leaf(std::move(v))); }
  static Ptr makeBranch(Ptr l, Ptr r) { return Ptr(new Branch(std::move(l), std::move(r))); }

  template <class F> static Ptr buildNode(uint32_t lo, uint32_t hi, F &init) {
    if (lo + 1 == hi)
      return makeLeaf(init(lo));
    uint32_t mid = lo + (hi - lo) / 2;
    return makeBranch(buildNode(lo, mid, init), buildNode(mid, hi, init));
  }

  static Ptr setCopy(const Ptr &p, uint32_t lo, uint32_t hi, uint32_t idx, const V &val) {
    if (lo + 1 == hi)
      return asLeaf(p.get())->value == val ? p : makeLeaf(val);
    const Branch *b = asBranch(p.get());
    uint32_t mid = lo + (hi - lo) / 2;
    if (idx < mid) {
      Ptr nl = setCopy(b->left, lo, mid, idx, val);
      return nl == b->left ? p : makeBranch(std::move(nl), b->right);
    }
    Ptr nr = setCopy(b->right, mid, hi, idx, val);
    return nr == b->right ? p : makeBranch(b->left, std::move(nr));
  }

  // Updates in place along unshared nodes (refs == 1), then switches to
  // path-copying at the first shared node.
  static void setIn(Ptr &slot, uint32_t lo, uint32_t hi, uint32_t idx, const V &val) {
    const Node *n = slot.get();
    if (lo + 1 == hi) {
      const Leaf *l = asLeaf(n);
      if (l->value == val)
        return;
      if (l->refs == 1) {
        const_cast<Leaf *>(l)->value = val;
        return;
      }
      slot = makeLeaf(val);
      return;
    }
    if (n->refs == 1) {
      auto *b = const_cast<Branch *>(asBranch(n));
      uint32_t mid = lo + (hi - lo) / 2;
      if (idx < mid)
        setIn(b->left, lo, mid, idx, val);
      else
        setIn(b->right, mid, hi, idx, val);
      return;
    }
    slot = setCopy(slot, lo, hi, idx, val);
  }

  static bool equalNodes(const Node *a, const Node *b, uint32_t lo, uint32_t hi) {
    if (a == b)
      return true;
    if (lo + 1 == hi)
      return asLeaf(a)->value == asLeaf(b)->value;
    const Branch *ba = asBranch(a), *bb = asBranch(b);
    uint32_t mid = lo + (hi - lo) / 2;
    return equalNodes(ba->left.get(), bb->left.get(), lo, mid) &&
           equalNodes(ba->right.get(), bb->right.get(), mid, hi);
  }

  template <class Pred>
  static bool allOfNodes(const Node *a, const Node *b, uint32_t lo, uint32_t hi, Pred &pred) {
    if (a == b)
      return true;
    if (lo + 1 == hi)
      return pred(asLeaf(a)->value, asLeaf(b)->value);
    const Branch *ba = asBranch(a), *bb = asBranch(b);
    uint32_t mid = lo + (hi - lo) / 2;
    return allOfNodes(ba->left.get(), bb->left.get(), lo, mid, pred) &&
           allOfNodes(ba->right.get(), bb->right.get(), mid, hi, pred);
  }

  template <class F>
  static Ptr combineNodes(const Ptr &a, const Ptr &b, uint32_t lo, uint32_t hi, F &f) {
    if (a == b)
      return a;
    if (lo + 1 == hi) {
      const Leaf *la = asLeaf(a.get()), *lb = asLeaf(b.get());
      V res = f(lo, la->value, lb->value);
      if (res == la->value)
        return a;
      if (res == lb->value)
        return b;
      return makeLeaf(std::move(res));
    }
    const Branch *ba = asBranch(a.get()), *bb = asBranch(b.get());
    uint32_t mid = lo + (hi - lo) / 2;
    Ptr l = combineNodes(ba->left, bb->left, lo, mid, f);
    Ptr r = combineNodes(ba->right, bb->right, mid, hi, f);
    if (l == ba->left && r == ba->right)
      return a;
    if (l == bb->left && r == bb->right)
      return b;
    return makeBranch(std::move(l), std::move(r));
  }

  static Ptr spliceNodes(const Ptr &a, const Ptr &b, uint32_t lo, uint32_t hi, uint32_t from,
                         uint32_t to) {
    if (a == b || to <= lo || hi <= from)
      return a;
    if (from <= lo && hi <= to)
      return b;
    const Branch *ba = asBranch(a.get()), *bb = asBranch(b.get());
    uint32_t mid = lo + (hi - lo) / 2;
    Ptr l = spliceNodes(ba->left, bb->left, lo, mid, from, to);
    Ptr r = spliceNodes(ba->right, bb->right, mid, hi, from, to);
    if (l == ba->left && r == ba->right)
      return a;
    return makeBranch(std::move(l), std::move(r));
  }

  template <class F> static void eachNode(const Node *n, uint32_t lo, uint32_t hi, F &f) {
    if (lo + 1 == hi) {
      f(lo, asLeaf(n)->value);
      return;
    }
    const Branch *b = asBranch(n);
    uint32_t mid = lo + (hi - lo) / 2;
    eachNode(b->left.get(), lo, mid, f);
    eachNode(b->right.get(), mid, hi, f);
  }

  Ptr root;
  uint32_t count = 0;
};

} // namespace vereda::util
