// Trie (memory/cellmap.h) against std::map: random sets and erases, with
// copies taken along the way that later writes to the original must leave
// as they were, and diff reporting exactly the keys whose cells differ, and
// diffLeft those of them the first map has.
#undef NDEBUG // the checks are the test
#include "memory/cellmap.h"
#include <cassert>
#include <cstdint>
#include <map>
#include <random>
#include <vector>

using vereda::memory::Trie;
using Key = std::pair<uint64_t, uint64_t>;
using Map = Trie<int>;
using Ref = std::map<Key, int>;

static void check(const Map &m, const Ref &r) {
  assert(m.size() == r.size());
  assert(m.firstObject() == (r.empty() ? std::nullopt :
                             std::optional<uint64_t>(r.begin()->first.first)));
  for (const auto &[k, v] : r) {
    const int *c = m.find(k);
    assert(c && *c == v);
  }
  auto objectIt = r.begin();
  m.forObjects([&](uint64_t o) {
    assert(objectIt != r.end() && objectIt->first.first == o);
    objectIt = r.upper_bound({o, ~uint64_t(0)});
  });
  assert(objectIt == r.end());
  auto it = r.begin();
  m.forEach([&](Key k, int v) {
    assert(it != r.end() && it->first == k && it->second == v);
    ++it;
  });
  assert(it == r.end());
  for (uint64_t o = 0; o < 4; ++o) {
    auto i = r.lower_bound({o, 0});
    m.forObject(o, [&](Key k, int v) {
      assert(i != r.end() && i->first == k && i->second == v);
      ++i;
    });
    assert(i == r.end() || i->first.first != o);
    auto first = r.lower_bound({o, 8}), last = r.upper_bound({o, 31});
    m.forRange(o, 8, 31, [&](Key k, int v) {
      assert(first != last && first->first == k && first->second == v);
      ++first;
    });
    assert(first == last);
    m.forRange(o, 31, 8, [](Key, int) { assert(false); });
  }
}

static void checkDiff(const Map &a, const Ref &ra, const Map &b, const Ref &rb) {
  std::map<Key, std::pair<const int *, const int *>> got;
  Map::diff(a, b, [&](Key k, const int *x, const int *y) {
    assert(!got.count(k));
    got[k] = {x, y};
  });
  std::map<Key, std::pair<const int *, const int *>> want;
  for (const auto &[k, v] : ra)
    if (auto j = rb.find(k); j == rb.end() || j->second != v)
      want[k] = {&v, j == rb.end() ? nullptr : &j->second};
  for (const auto &[k, v] : rb)
    if (!ra.count(k))
      want[k] = {nullptr, &v};
  assert(got.size() == want.size());
  std::map<uint64_t, unsigned> counts;
  Map::diffPruned(a, b, [&](uint64_t o) { return counts[o] >= 2; },
                  [&](Key k, const int *x, const int *y) {
                    assert(want.count(k));
                    assert(++counts[k.first] <= 2);
                  });
  for (auto [k, xy] : want)
    assert(counts[k.first] > 0);
  for (const auto &[k, xy] : want) {
    auto g = got.find(k);
    assert(g != got.end());
    assert(!xy.first == !g->second.first && (!xy.first || *xy.first == *g->second.first));
    assert(!xy.second == !g->second.second && (!xy.second || *xy.second == *g->second.second));
  }
  std::map<Key, std::pair<const int *, const int *>> left;
  Map::diffLeft(a, b, [&](Key k, const int *x, const int *y) {
    assert(x && !left.count(k));
    left[k] = {x, y};
  });
  size_t inA = 0;
  for (const auto &[k, xy] : want) {
    if (!xy.first)
      continue;
    ++inA;
    auto g = left.find(k);
    assert(g != left.end() && *g->second.first == *xy.first);
    assert(!xy.second == !g->second.second && (!xy.second || *xy.second == *g->second.second));
  }
  assert(left.size() == inA);
}

int main() {
  const auto empty = Map::liveNodeCount();
  {
    Map m;
    m.set({0, 0}, 1);
    m.set({0, 1}, 2);
    assert(Map::liveNodeCount() == empty + 3);
    Map snapshot = m;
    assert(Map::liveNodeCount() == empty + 3);
    m.set({0, 0}, 3);
    assert(Map::liveNodeCount() == empty + 5);
    for (int i = 4; i < 100; ++i) {
      Map transient = m;
      m.set({0, 0}, i);
      assert(Map::liveNodeCount() == empty + 7);
    }
    assert(Map::liveNodeCount() == empty + 5);
    m.clear();
    assert(Map::liveNodeCount() == empty + 3);
  }
  assert(Map::liveNodeCount() == empty);

  std::mt19937_64 rng(5);
  for (int round = 0; round < 200; ++round) {
    Map m;
    Ref r;
    std::vector<std::pair<Map, Ref>> snaps;
    for (int step = 0; step < 300; ++step) {
      Key k{rng() % 4, rng() % 3 ? rng() % 64 : rng()}; // dense offsets, some far apart
      switch (rng() % 10) {
      case 0: { // a copy, which later writes to m must not change
        snaps.emplace_back(m, r);
        assert(snaps.back().first.same(m));
        break;
      }
      case 1: { // erase an object or a range of it
        uint64_t lo = rng() % 64, hi = lo + rng() % 16;
        if (rng() % 2) {
          m.eraseObject(k.first);
          r.erase(r.lower_bound({k.first, 0}), r.upper_bound({k.first, ~uint64_t(0)}));
        } else {
          m.eraseRange(k.first, lo, hi);
          r.erase(r.lower_bound({k.first, lo}), r.upper_bound({k.first, hi}));
        }
        break;
      }
      default: { // set, often to the value already there
        int v = int(rng() % 4);
        m.set(k, v);
        r[k] = v;
        break;
      }
      }
      if (step % 50 == 0)
        check(m, r);
    }
    check(m, r);
    for (const auto &[s, sr] : snaps) {
      check(s, sr);
      checkDiff(s, sr, m, r);
      if (sr != r)
        assert(!s.same(m));
    }
    if (snaps.size() > 1)
      checkDiff(snaps.front().first, snaps.front().second, snaps.back().first,
                snaps.back().second);
  }
  return 0;
}
