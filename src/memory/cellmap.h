// Stage memory: a persistent map from (object, offset) to a byte's data and
// provenance terms, for the known bytes of a memory state; the encoder keeps
// its path facts in one too (Trie of another cell type).
//
// Copying a map copies one pointer, and a change rebuilds only the path to
// its key, so the walker can keep a state per arrival at a block without
// copying its bytes. The map is a big-endian Patricia trie on the 128-bit key
// object:offset: its shape depends only on its keys, so two maps that grew
// from one share whole subtrees, which diff() skips. In-order iteration is in
// key order, and an object's keys are one subtree.
#pragma once
#include "encode/terms.h"
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <optional>
#include <utility>

namespace vereda::memory {

struct Cell {
  encode::Term data, prov;
  bool operator==(const Cell &o) const { return data == o.data && prov == o.prov; }
};

template <class C> class Trie {
public:
  using Key = std::pair<uint64_t, uint64_t>;

  size_t size() const { return root ? nodeSize(root.get()) : 0; }
  // Nodes still retained by any map or snapshot, counted once despite sharing.
  static uint64_t liveNodeCount() { return liveNodes; }
  bool same(const Trie &o) const { return root == o.root; }
  // The lowest object id, without visiting its bytes.
  std::optional<uint64_t> firstObject() const {
    const Node *n = root.get();
    if (!n) return std::nullopt;
    while (n->isBranch() && n->bitPos >= 64)
      n = asBranch(n)->left.get();
    return n->prefixHi;
  }
  bool hasObject(uint64_t o) const { return objectNode(o) != nullptr; }
  size_t objectSize(uint64_t o) const {
    const Node *n = objectNode(o);
    return n ? nodeSize(n) : 0;
  }

  const C *find(Key k) const {
    U u = pack(k);
    const Node *n = root.get();
    while (n && n->isBranch()) {
      const auto *b = asBranch(n);
      if (!inside(u, b))
        return nullptr;
      n = (u & b->bit()) ? b->right.get() : b->left.get();
    }
    return n && n->prefix() == u ? &asLeaf(n)->cell : nullptr;
  }
  void set(Key k, const C &c) { setIn(root, pack(k), c); }
  void eraseObject(uint64_t o) { root = erase(root, pack({o, 0}), pack({o, ~uint64_t(0)})); }
  void eraseRange(uint64_t o, uint64_t lo, uint64_t hi) {
    root = erase(root, pack({o, lo}), pack({o, hi}));
  }
  void clear() { root.reset(); }

  // f(object) once per object, skipping its byte subtree.
  template <class F> void forObjects(F &&f) const { eachObject(root.get(), f); }

  // f(key, cell) in key order.
  template <class F> void forEach(F &&f) const { each(root.get(), f); }
  template <class F> void forObject(uint64_t o, F &&f) const {
    range(root.get(), pack({o, 0}), pack({o, ~uint64_t(0)}), f);
  }
  // f(key, cell) for an inclusive byte range, skipping unrelated subtrees.
  template <class F> void forRange(uint64_t o, uint64_t lo, uint64_t hi, F &&f) const {
    if (lo <= hi)
      range(root.get(), pack({o, lo}), pack({o, hi}), f);
  }
  // f(key, a's cell or null, b's cell or null) once for each key whose cells
  // differ, skipping subtrees a and b share.
  template <class F> static void diff(const Trie &a, const Trie &b, F &&f) {
    diffNodes(a.root.get(), b.root.get(), f);
  }
  // As diff, but stop visiting an object once skip(object) becomes true.
  template <class Skip, class F>
  static void diffPruned(const Trie &a, const Trie &b, Skip skip, F &&f) {
    diffNodes(a.root.get(), b.root.get(), f, skip);
  }
  // f(key, a's cell, b's cell or null) for each key of a whose cell b lacks
  // or holds otherwise, without visiting the keys only b has: a cost in what
  // a has apart from b, however much b has apart from a.
  template <class F> static void diffLeft(const Trie &a, const Trie &b, F &&f) {
    diffNodes<F &, false>(a.root.get(), b.root.get(), f);
  }

private:
  inline static uint64_t liveNodes = 0;
  using U = unsigned __int128;
  static constexpr uint8_t LeafBit = 255;

  // Intrusively refcounted split Leaf/Branch nodes keep the per-byte footprint
  // small (40/48 B instead of 128 B with std::shared_ptr). Vereda walks on one
  // thread, so non-atomic counts suffice.
  struct Node {
    mutable uint32_t refs = 1;
    uint8_t bitPos; // LeafBit for a leaf; 0..127 for a branch's distinguishing bit
    uint64_t prefixHi, prefixLo;
    Node(uint8_t b, U p) : bitPos(b), prefixHi(uint64_t(p >> 64)), prefixLo(uint64_t(p)) {
      ++liveNodes;
    }
    ~Node() { --liveNodes; }
    bool isBranch() const { return bitPos != LeafBit; }
    U prefix() const { return (U(prefixHi) << 64) | prefixLo; }
    U bit() const { return U(1) << bitPos; }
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
    void reset() {
      release();
      p = nullptr;
    }
    const Node *get() const { return p; }
    explicit operator bool() const { return p != nullptr; }
    bool operator==(const Ptr &o) const { return p == o.p; }

  private:
    void release() {
      if (p && --p->refs == 0)
        destroy(p);
    }
    const Node *p = nullptr;
  };

  struct Leaf : Node {
    C cell;
    Leaf(U k, const C &c) : Node(LeafBit, k), cell(c) {}
  };
  struct Branch : Node {
    size_t size;
    Ptr left, right;
    Branch(U p, uint8_t b, size_t n, Ptr l, Ptr r)
        : Node(b, p), size(n), left(std::move(l)), right(std::move(r)) {}
  };

  static const Leaf *asLeaf(const Node *n) { return static_cast<const Leaf *>(n); }
  static const Branch *asBranch(const Node *n) { return static_cast<const Branch *>(n); }
  static size_t nodeSize(const Node *n) { return n->isBranch() ? asBranch(n)->size : 1; }
  static void destroy(const Node *n) {
    if (n->isBranch())
      delete asBranch(n);
    else
      delete asLeaf(n);
  }

  Ptr root;

  static U pack(Key k) { return (U(k.first) << 64) | k.second; }
  static Key unpack(U u) { return {uint64_t(u >> 64), uint64_t(u)}; }
  static U above(U u, U bit) { return u & ~((bit << 1) - 1); } // the bits above bit
  static bool inside(U u, const Node *n) { return above(u, n->bit()) == n->prefix(); }
  static U last(const Node *n) {
    return n->isBranch() ? n->prefix() | ((n->bit() << 1) - 1) : n->prefix();
  }
  static uint8_t highestPos(U x) {
    uint64_t hi = uint64_t(x >> 64);
    return hi ? uint8_t(127 - __builtin_clzll(hi)) : uint8_t(63 - __builtin_clzll(uint64_t(x)));
  }

  static Ptr leaf(U k, const C &c) { return Ptr(new Leaf(k, c)); }
  static Ptr branch(U prefix, uint8_t bitPos, Ptr l, Ptr r) {
    size_t n = nodeSize(l.get()) + nodeSize(r.get());
    return Ptr(new Branch(prefix, bitPos, n, std::move(l), std::move(r)));
  }
  // Two trees whose keys differ above both their branch bits.
  static Ptr join(U p0, Ptr t0, U p1, Ptr t1) {
    uint8_t pos = highestPos(p0 ^ p1);
    U m = U(1) << pos;
    return (p0 & m) ? branch(above(p0, m), pos, std::move(t1), std::move(t0))
                    : branch(above(p0, m), pos, std::move(t0), std::move(t1));
  }

  static Ptr insert(const Ptr &t, U k, const C &c) {
    if (!t)
      return leaf(k, c);
    const Node *n = t.get();
    if (!n->isBranch()) {
      if (n->prefix() != k)
        return join(k, leaf(k, c), n->prefix(), t);
      return asLeaf(n)->cell == c ? t : leaf(k, c);
    }
    const Branch *b = asBranch(n);
    if (!inside(k, b))
      return join(k, leaf(k, c), b->prefix(), t);
    if (k & b->bit()) {
      Ptr r = insert(b->right, k, c);
      return r == b->right ? t : branch(b->prefix(), b->bitPos, b->left, std::move(r));
    }
    Ptr l = insert(b->left, k, c);
    return l == b->left ? t : branch(b->prefix(), b->bitPos, std::move(l), b->right);
  }

  // insert, but changing in place the nodes no other map shares: down from
  // slot while each node has one reference, so a map written again and
  // again since it was last copied allocates only for new keys. At the
  // first shared node it copies the rest of the path, as insert does, and
  // so leaves every copy as it was. Whether the key is new, for the sizes.
  static bool setIn(Ptr &slot, U k, const C &c) {
    const Node *n = slot.get();
    if (!n || n->refs != 1) {
      size_t before = n ? nodeSize(n) : 0;
      slot = insert(slot, k, c);
      return nodeSize(slot.get()) != before;
    }
    if (!n->isBranch()) {
      if (n->prefix() != k) {
        slot = join(k, leaf(k, c), n->prefix(), std::move(slot));
        return true;
      }
      if (!(asLeaf(n)->cell == c))
        const_cast<Leaf *>(asLeaf(n))->cell = c;
      return false;
    }
    auto *b = const_cast<Branch *>(asBranch(n));
    if (!inside(k, b)) {
      slot = join(k, leaf(k, c), b->prefix(), std::move(slot));
      return true;
    }
    bool added = setIn((k & b->bit()) ? b->right : b->left, k, c);
    b->size += added;
    return added;
  }

  // Removes the keys in [lo, hi].
  static Ptr erase(const Ptr &t, U lo, U hi) {
    if (!t)
      return t;
    const Node *n = t.get();
    if (last(n) < lo || n->prefix() > hi)
      return t;
    if (lo <= n->prefix() && last(n) <= hi)
      return {};
    const Branch *b = asBranch(n);
    Ptr l = erase(b->left, lo, hi), r = erase(b->right, lo, hi);
    if (l == b->left && r == b->right)
      return t;
    if (!l || !r)
      return l ? l : r;
    return branch(b->prefix(), b->bitPos, std::move(l), std::move(r));
  }

  const Node *objectNode(uint64_t o) const {
    U lo = pack({o, 0}), hi = pack({o, ~uint64_t(0)});
    const Node *n = root.get();
    while (n) {
      if (last(n) < lo || n->prefix() > hi)
        return nullptr;
      if (lo <= n->prefix() && last(n) <= hi)
        return n;
      const Branch *b = asBranch(n);
      n = (lo & b->bit()) ? b->right.get() : b->left.get();
    }
    return nullptr;
  }

  template <class F> static void eachObject(const Node *n, F &&f) {
    if (!n)
      return;
    if (!n->isBranch() || n->bitPos < 64) {
      f(n->prefixHi);
      return;
    }
    eachObject(asBranch(n)->left.get(), f);
    eachObject(asBranch(n)->right.get(), f);
  }

  template <class Skip> static bool pruned(const Node *n, const Skip &skip) {
    if constexpr (std::is_same_v<Skip, std::nullptr_t>)
      return false;
    else
      return n && (!n->isBranch() || n->bitPos < 64) && skip(n->prefixHi);
  }

  template <class F, class Skip = std::nullptr_t>
  static void each(const Node *n, F &&f, const Skip &skip = nullptr) {
    if (!n || pruned(n, skip))
      return;
    if (!n->isBranch()) {
      f(unpack(n->prefix()), asLeaf(n)->cell);
      return;
    }
    const Branch *b = asBranch(n);
    each(b->left.get(), f, skip);
    each(b->right.get(), f, skip);
  }
  template <class F> static void range(const Node *n, U lo, U hi, F &&f) {
    if (!n || last(n) < lo || n->prefix() > hi)
      return;
    if (!n->isBranch()) {
      f(unpack(n->prefix()), asLeaf(n)->cell);
      return;
    }
    const Branch *b = asBranch(n);
    range(b->left.get(), lo, hi, f);
    range(b->right.get(), lo, hi, f);
  }

  // The cell at u below n, or null.
  static const C *findIn(const Node *n, U u) {
    while (n && n->isBranch()) {
      const auto *b = asBranch(n);
      if (!inside(u, b))
        return nullptr;
      n = (u & b->bit()) ? b->right.get() : b->left.get();
    }
    return n && n->prefix() == u ? &asLeaf(n)->cell : nullptr;
  }

  // Both false: only a's keys (diffLeft).
  template <class F, bool Both = true, class Skip = std::nullptr_t>
  static void diffNodes(const Node *a, const Node *b, F &&f, const Skip &skip = nullptr) {
    if (pruned(a, skip))
      a = nullptr;
    if (pruned(b, skip))
      b = nullptr;
    if (a == b)
      return;
    auto onlyA = [&](const Node *n) {
      each(n, [&](Key k, const C &c) { f(k, &c, nullptr); }, skip);
    };
    auto onlyB = [&](const Node *n) {
      if constexpr (Both)
        each(n, [&](Key k, const C &c) { f(k, nullptr, &c); }, skip);
    };
    if constexpr (!Both)
      if (a && !a->isBranch()) { // one key of a: look it up in b
        const C *other = findIn(b, a->prefix());
        if (!other || !(*other == asLeaf(a)->cell))
          f(unpack(a->prefix()), &asLeaf(a)->cell, other);
        return;
      }
    if (!a || !b) {
      a ? onlyA(a) : onlyB(b);
      return;
    }
    // A leaf on one side: look its key up on the other.
    if (!a->isBranch() || !b->isBranch()) {
      const Leaf *l = a->isBranch() ? asLeaf(b) : asLeaf(a);
      const Node *t = a->isBranch() ? a : b;
      Key k = unpack(l->prefix());
      const C *other = nullptr;
      each(t, [&](Key kt, const C &c) {
        if (kt == k)
          other = &c;
        else if (t == a)
          f(kt, &c, nullptr);
        else
          f(kt, nullptr, &c);
      }, skip);
      if (!pruned(l, skip) && (!other || !(*other == l->cell))) {
        if (l == a)
          f(k, &l->cell, other);
        else if (Both || other)
          f(k, other, &l->cell);
      }
      return;
    }
    const Branch *ba = asBranch(a), *bb = asBranch(b);
    if (ba->bitPos == bb->bitPos && ba->prefix() == bb->prefix()) {
      diffNodes<F, Both>(ba->left.get(), bb->left.get(), f, skip);
      diffNodes<F, Both>(ba->right.get(), bb->right.get(), f, skip);
    } else if (ba->bitPos > bb->bitPos && inside(bb->prefix(), ba)) { // b within one side of a
      if (bb->prefix() & ba->bit()) {
        onlyA(ba->left.get());
        diffNodes<F, Both>(ba->right.get(), bb, f, skip);
      } else {
        diffNodes<F, Both>(ba->left.get(), bb, f, skip);
        onlyA(ba->right.get());
      }
    } else if (bb->bitPos > ba->bitPos && inside(ba->prefix(), bb)) {
      if (ba->prefix() & bb->bit()) {
        onlyB(bb->left.get());
        diffNodes<F, Both>(ba, bb->right.get(), f, skip);
      } else {
        diffNodes<F, Both>(ba, bb->left.get(), f, skip);
        onlyB(bb->right.get());
      }
    } else {
      onlyA(ba);
      onlyB(bb);
    }
  }
};

using CellMap = Trie<Cell>;

} // namespace vereda::memory
