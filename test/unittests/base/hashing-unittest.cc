// Copyright 2014 the V8 project authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "src/base/hashing.h"

#include <array>
#include <limits>
#include <list>
#include <set>
#include <span>
#include <vector>

#include "test/unittests/test-utils.h"

namespace v8 {
namespace base {

TEST(HashingTest, HashBool) {
  hash<bool> h, h1, h2;
  EXPECT_EQ(h1(true), h2(true));
  EXPECT_EQ(h1(false), h2(false));
  EXPECT_NE(h(true), h(false));
}

TEST(HashingTest, HashFloatZero) {
  hash<float> h;
  EXPECT_EQ(h(0.0f), h(-0.0f));
}

TEST(HashingTest, HashDoubleZero) {
  hash<double> h;
  EXPECT_EQ(h(0.0), h(-0.0));
}

namespace {

inline int64_t GetRandomSeedFromFlag(int random_seed) {
  return random_seed ? random_seed : TimeTicks::Now().ToInternalValue();
}

}  // namespace

template <typename T>
class HashingTest : public ::testing::Test {
 public:
  HashingTest()
      : rng_(GetRandomSeedFromFlag(::v8::internal::v8_flags.random_seed)) {}
  ~HashingTest() override = default;
  HashingTest(const HashingTest&) = delete;
  HashingTest& operator=(const HashingTest&) = delete;

  RandomNumberGenerator* rng() { return &rng_; }

 private:
  RandomNumberGenerator rng_;
};

using HashingTypes =
    ::testing::Types<signed char, unsigned char,
                     short,                    // NOLINT(runtime/int)
                     unsigned short,           // NOLINT(runtime/int)
                     int, unsigned int, long,  // NOLINT(runtime/int)
                     unsigned long,            // NOLINT(runtime/int)
                     long long,                // NOLINT(runtime/int)
                     unsigned long long,       // NOLINT(runtime/int)
                     int8_t, uint8_t, int16_t, uint16_t, int32_t, uint32_t,
                     int64_t, uint64_t, float, double>;

TYPED_TEST_SUITE(HashingTest, HashingTypes);

TYPED_TEST(HashingTest, EqualToImpliesSameHashCode) {
  hash<TypeParam> h;
  std::equal_to<TypeParam> e;
  TypeParam values[32];
  this->rng()->NextBytes(values, sizeof(values));
  TRACED_FOREACH(TypeParam, v1, values) {
    TRACED_FOREACH(TypeParam, v2, values) {
      if (e(v1, v2)) {
        EXPECT_EQ(h(v1), h(v2));
      }
    }
  }
}

TYPED_TEST(HashingTest, HashEqualsHashValue) {
  for (int i = 0; i < 128; ++i) {
    TypeParam v;
    this->rng()->NextBytes(&v, sizeof(v));
    hash<TypeParam> h;
    EXPECT_EQ(h(v), hash_value(v));
  }
}

TYPED_TEST(HashingTest, HashIsStateless) {
  hash<TypeParam> h1, h2;
  for (int i = 0; i < 128; ++i) {
    TypeParam v;
    this->rng()->NextBytes(&v, sizeof(v));
    EXPECT_EQ(h1(v), h2(v));
  }
}

TYPED_TEST(HashingTest, HashIsOkish) {
  std::set<TypeParam> vs;
  for (size_t i = 0; i < 128; ++i) {
    TypeParam v;
    this->rng()->NextBytes(&v, sizeof(v));
    vs.insert(v);
  }
  std::set<size_t> hs;
  for (const auto& v : vs) {
    hash<TypeParam> h;
    hs.insert(h(v));
  }
  EXPECT_LE(vs.size() / 4u, hs.size());
}

TYPED_TEST(HashingTest, HashValueArrayUsesHashRange) {
  TypeParam values[128];
  this->rng()->NextBytes(&values, sizeof(values));
  EXPECT_EQ(hash_range(values, values + arraysize(values)), hash_value(values));
}

TYPED_TEST(HashingTest, HashSpanUsesHashRange) {
  TypeParam values[128];
  this->rng()->NextBytes(&values, sizeof(values));
  const size_t expected = hash_range(values, values + arraysize(values));

  std::span<TypeParam> dynamic_span(values);
  std::span<const TypeParam> const_dynamic_span(values);
  std::span<TypeParam, 128> static_span(values);
  std::span<const TypeParam, 128> const_static_span(values);

  EXPECT_EQ(expected, hash<std::span<TypeParam>>{}(dynamic_span));
  EXPECT_EQ(expected, hash<std::span<const TypeParam>>{}(const_dynamic_span));
  EXPECT_EQ(expected, (hash<std::span<TypeParam, 128>>{}(static_span)));
  EXPECT_EQ(expected,
            (hash<std::span<const TypeParam, 128>>{}(const_static_span)));

  EXPECT_EQ(expected, hash_value(dynamic_span));
  EXPECT_EQ(expected, hash_value(const_dynamic_span));
  EXPECT_EQ(expected, hash_value(static_span));
  EXPECT_EQ(expected, hash_value(const_static_span));

  const size_t expected_combined = Hasher{}.AddHash(expected).hash();
  EXPECT_EQ(expected_combined, Hasher::Combine(dynamic_span));
  EXPECT_EQ(expected_combined, Hasher::Combine(const_dynamic_span));
  EXPECT_EQ(expected_combined, Hasher::Combine(static_span));
  EXPECT_EQ(expected_combined, Hasher::Combine(const_static_span));

  const size_t expected_empty = hash_range(values, values);
  std::span<TypeParam> empty_dynamic_span{};
  std::span<const TypeParam> empty_const_dynamic_span{};
  std::span<TypeParam, 0> empty_static_span(values, 0);

  EXPECT_EQ(expected_empty, hash<std::span<TypeParam>>{}(empty_dynamic_span));
  EXPECT_EQ(expected_empty,
            hash<std::span<const TypeParam>>{}(empty_const_dynamic_span));
  EXPECT_EQ(expected_empty,
            (hash<std::span<TypeParam, 0>>{}(empty_static_span)));

  EXPECT_EQ(expected_empty, hash_value(empty_dynamic_span));
  EXPECT_EQ(expected_empty, hash_value(empty_const_dynamic_span));
  EXPECT_EQ(expected_empty, hash_value(empty_static_span));

  const size_t expected_empty_combined =
      Hasher{}.AddHash(expected_empty).hash();
  EXPECT_EQ(expected_empty_combined, Hasher::Combine(empty_dynamic_span));
  EXPECT_EQ(expected_empty_combined, Hasher::Combine(empty_const_dynamic_span));
  EXPECT_EQ(expected_empty_combined, Hasher::Combine(empty_static_span));
}

TYPED_TEST(HashingTest, BitEqualTo) {
  bit_equal_to<TypeParam> pred;
  for (size_t i = 0; i < 128; ++i) {
    TypeParam v1, v2;
    this->rng()->NextBytes(&v1, sizeof(v1));
    this->rng()->NextBytes(&v2, sizeof(v2));
    EXPECT_PRED2(pred, v1, v1);
    EXPECT_PRED2(pred, v2, v2);
    EXPECT_EQ(memcmp(&v1, &v2, sizeof(TypeParam)) == 0, pred(v1, v2));
  }
}

TYPED_TEST(HashingTest, BitEqualToImpliesSameBitHash) {
  bit_hash<TypeParam> h;
  bit_equal_to<TypeParam> e;
  TypeParam values[32];
  this->rng()->NextBytes(&values, sizeof(values));
  TRACED_FOREACH(TypeParam, v1, values) {
    TRACED_FOREACH(TypeParam, v2, values) {
      if (e(v1, v2)) {
        EXPECT_EQ(h(v1), h(v2));
      }
    }
  }
}

namespace {

struct Foo {
  int x;
  double y;
};

size_t hash_value(Foo const& v) { return hash_combine(v.x, v.y); }

}  // namespace

TEST(HashingTest, HashUsesArgumentDependentLookup) {
  const int kIntValues[] = {std::numeric_limits<int>::min(), -1, 0, 1, 42,
                            std::numeric_limits<int>::max()};
  const double kDoubleValues[] = {
      std::numeric_limits<double>::min(), -1, -0, 0, 1,
      std::numeric_limits<double>::max()};
  TRACED_FOREACH(int, x, kIntValues) {
    TRACED_FOREACH(double, y, kDoubleValues) {
      hash<Foo> h;
      Foo foo = {x, y};
      EXPECT_EQ(hash_combine(x, y), h(foo));
      std::span<const Foo> foo_span(&foo, 1);
      EXPECT_EQ(hash_range(&foo, &foo + 1),
                hash<std::span<const Foo>>{}(foo_span));
      EXPECT_EQ(hash_range(&foo, &foo + 1), hash_value(foo_span));
    }
  }
}

TEST(HashingTest, BitEqualToFloat) {
  bit_equal_to<float> pred;
  EXPECT_FALSE(pred(0.0f, -0.0f));
  EXPECT_FALSE(pred(-0.0f, 0.0f));
  float const qNaN = std::numeric_limits<float>::quiet_NaN();
  float const sNaN = std::numeric_limits<float>::signaling_NaN();
  EXPECT_PRED2(pred, qNaN, qNaN);
  EXPECT_PRED2(pred, sNaN, sNaN);
}

TEST(HashingTest, BitHashFloatDifferentForZeroAndMinusZero) {
  bit_hash<float> h;
  EXPECT_NE(h(0.0f), h(-0.0f));
}

TEST(HashingTest, BitEqualToDouble) {
  bit_equal_to<double> pred;
  EXPECT_FALSE(pred(0.0, -0.0));
  EXPECT_FALSE(pred(-0.0, 0.0));
  double const qNaN = std::numeric_limits<double>::quiet_NaN();
  double const sNaN = std::numeric_limits<double>::signaling_NaN();
  EXPECT_PRED2(pred, qNaN, qNaN);
  EXPECT_PRED2(pred, sNaN, sNaN);
}

TEST(HashingTest, BitHashDoubleDifferentForZeroAndMinusZero) {
  bit_hash<double> h;
  EXPECT_NE(h(0.0), h(-0.0));
}

namespace {

enum class ScopedTestEnum : uint16_t { kZero = 0, kOne = 1, kTwo = 2 };

enum class CustomHashEnum : uint16_t { kAliasA = 1, kAliasB = 2, kOther = 3 };

size_t hash_value(CustomHashEnum e) {
  return e == CustomHashEnum::kOther ? 2 : 1;
}

struct NoPaddingAdlStruct {
  uint32_t a;
  uint32_t ignored;
};

size_t hash_value(const NoPaddingAdlStruct& s) {
  return v8::base::hash_value(s.a);
}

// Minimal iterator that does not satisfy std::contiguous_iterator.
template <typename T>
class MinimalInputIter {
 public:
  explicit MinimalInputIter(const T* p) : p_(p) {}
  const T& operator*() const { return *p_; }
  MinimalInputIter& operator++() {
    ++p_;
    return *this;
  }
  bool operator!=(const MinimalInputIter& other) const {
    return p_ != other.p_;
  }

 private:
  const T* p_;
};

template <typename T>
void CheckContainerConsistency(const T* data, size_t count) {
  std::vector<T> vec(data, data + count);
  const std::vector<T>& cvec = vec;
  std::span<T> sp(vec);
  std::span<const T> csp(vec);
  const size_t expected = Hasher{}.AddRange(data, data + count).hash();
  EXPECT_EQ(expected, Hasher{}.AddRange(vec.begin(), vec.end()).hash());
  EXPECT_EQ(expected, Hasher{}.AddRange(cvec.begin(), cvec.end()).hash());
  EXPECT_EQ(expected, Hasher{}.AddRange(sp.begin(), sp.end()).hash());
  EXPECT_EQ(expected, Hasher{}.AddRange(csp.begin(), csp.end()).hash());
  EXPECT_EQ(expected, v8::base::hash_value(csp));
}

static_assert(detail::BulkHashableIterator<uint8_t*>);
static_assert(detail::BulkHashableIterator<const uint8_t*>);
static_assert(detail::BulkHashableIterator<std::vector<uint8_t>::iterator>);
static_assert(
    detail::BulkHashableIterator<std::vector<uint8_t>::const_iterator>);
static_assert(detail::BulkHashableIterator<std::span<const uint8_t>::iterator>);
static_assert(detail::BulkHashableIterator<const bool*>);
static_assert(detail::BulkHashableIterator<const char*>);
static_assert(detail::BulkHashableIterator<uint16_t*>);
static_assert(detail::BulkHashableIterator<uint32_t*>);
static_assert(detail::BulkHashableIterator<uint64_t*>);

static_assert(!detail::BulkHashableIterator<volatile uint8_t*>);
static_assert(!detail::BulkHashableIterator<const volatile uint8_t*>);
static_assert(!detail::BulkHashableIterator<float*>);
static_assert(!detail::BulkHashableIterator<double*>);
static_assert(!detail::BulkHashableIterator<uint8_t**>);
static_assert(!detail::BulkHashableIterator<ScopedTestEnum*>);
static_assert(!detail::BulkHashableIterator<CustomHashEnum*>);
static_assert(std::has_unique_object_representations_v<NoPaddingAdlStruct>);
static_assert(!detail::BulkHashableIterator<NoPaddingAdlStruct*>);
static_assert(!detail::BulkHashableIterator<std::vector<bool>::iterator>);
static_assert(!detail::BulkHashableIterator<std::list<uint8_t>::iterator>);
static_assert(!detail::BulkHashableIterator<std::reverse_iterator<uint8_t*>>);
static_assert(!detail::BulkHashableIterator<std::move_iterator<uint8_t*>>);
static_assert(!detail::BulkHashableIterator<MinimalInputIter<uint8_t>>);

}  // namespace

TEST(HashingTest, AddRangeContiguousConsistency) {
  constexpr size_t kMaxLen = 128;
  std::array<uint8_t, kMaxLen> u8{};
  std::array<uint16_t, kMaxLen> u16{};
  std::array<uint32_t, kMaxLen> u32{};
  std::array<uint64_t, kMaxLen> u64{};
  std::array<char, kMaxLen> ch{};
  std::array<ScopedTestEnum, kMaxLen> en{};
  bool bools[kMaxLen]{};

  for (size_t i = 0; i < kMaxLen; ++i) {
    u8[i] = static_cast<uint8_t>(i * 37 + 1);
    u16[i] = static_cast<uint16_t>(i * 1009 + 3);
    u32[i] = static_cast<uint32_t>(i * 100003 + 7);
    u64[i] = static_cast<uint64_t>(i) * 0x9e3779b97f4a7c15ULL + 11;
    ch[i] = static_cast<char>('a' + (i % 26));
    en[i] = static_cast<ScopedTestEnum>(i % 3);
    bools[i] = (i % 2) == 0;
  }

  for (size_t len = 0; len <= kMaxLen; ++len) {
    CheckContainerConsistency(u8.data(), len);
    CheckContainerConsistency(u16.data(), len);
    CheckContainerConsistency(u32.data(), len);
    CheckContainerConsistency(u64.data(), len);
    CheckContainerConsistency(ch.data(), len);
    CheckContainerConsistency(en.data(), len);
    const size_t expected_bool = Hasher{}.AddRange(bools, bools + len).hash();
    std::span<const bool> bool_span(bools, len);
    EXPECT_EQ(expected_bool, Hasher{}.AddRange(bool_span).hash());
  }

  // Unaligned sub-ranges.
  EXPECT_EQ(Hasher{}.AddRange(u8.data() + 1, u8.data() + 65).hash(),
            Hasher{}.AddRange(u8.begin() + 1, u8.begin() + 65).hash());
  EXPECT_EQ(Hasher{}.AddRange(u32.data() + 3, u32.data() + 37).hash(),
            Hasher{}.AddRange(u32.begin() + 3, u32.begin() + 37).hash());
}

TEST(HashingTest, AddRangeEmptyOrderAndSingleBitFlip) {
  std::array<uint8_t, 128> buf{};
  for (size_t i = 0; i < buf.size(); ++i) {
    buf[i] = static_cast<uint8_t>(i * 29 + 5);
  }

  // Empty range leaves hash unchanged (default and custom seed).
  EXPECT_EQ(Hasher{}.hash(), Hasher{}.AddRange(buf.data(), buf.data()).hash());
  EXPECT_EQ(0x12345u, Hasher{0x12345u}.AddRange(buf.data(), buf.data()).hash());

  // Order sensitivity.
  std::array<uint32_t, 4> a{1, 2, 3, 4};
  std::array<uint32_t, 4> b{1, 3, 2, 4};
  EXPECT_NE(Hasher{}.AddRange(a).hash(), Hasher{}.AddRange(b).hash());

  // Seed sensitivity and chaining on non-empty ranges.
  EXPECT_NE(Hasher{1}.AddRange(a).hash(), Hasher{2}.AddRange(a).hash());
  EXPECT_NE(Hasher{}.Add(1).AddRange(a).hash(),
            Hasher{}.Add(2).AddRange(a).hash());

  // Single-bit flip sensitivity at first, middle, and last byte across
  // lengths 1..128, plus a 300-byte range above rapidhash's 48-byte loop.
  for (size_t len = 1; len <= buf.size(); ++len) {
    size_t base_h = Hasher{}.AddRange(buf.data(), buf.data() + len).hash();
    for (size_t pos : {size_t{0}, len / 2, len - 1}) {
      std::array<uint8_t, 128> flipped = buf;
      flipped[pos] ^= 0x08;
      size_t flip_h =
          Hasher{}.AddRange(flipped.data(), flipped.data() + len).hash();
      EXPECT_NE(base_h, flip_h);
    }
  }
  std::array<uint8_t, 300> large_buf{};
  for (size_t i = 0; i < large_buf.size(); ++i) {
    large_buf[i] = static_cast<uint8_t>(i * 13 + 7);
  }
  std::array<uint8_t, 300> large_flipped = large_buf;
  large_flipped[299] ^= 0x80;
  EXPECT_NE(Hasher{}.AddRange(large_buf).hash(),
            Hasher{}.AddRange(large_flipped).hash());

  // High-byte flip on last element of multi-byte integral array.
  std::array<uint64_t, 4> u64_a{1, 2, 3, 4};
  std::array<uint64_t, 4> u64_b = u64_a;
  u64_b.back() ^= uint64_t{1} << 63;
  EXPECT_NE(Hasher{}.AddRange(u64_a).hash(), Hasher{}.AddRange(u64_b).hash());
}

TEST(HashingTest, AddRangeFallbackPaths) {
  // float / double must normalize -0.0 and +0.0 via Add(*first).
  float f_pos[] = {0.0f, 1.5f, 0.0f};
  float f_neg[] = {-0.0f, 1.5f, -0.0f};
  EXPECT_EQ(Hasher{}.AddRange(f_pos, f_pos + 3).hash(),
            Hasher{}.AddRange(f_neg, f_neg + 3).hash());

  double d_pos[] = {0.0, 2.5, 0.0};
  double d_neg[] = {-0.0, 2.5, -0.0};
  EXPECT_EQ(Hasher{}.AddRange(d_pos, d_pos + 3).hash(),
            Hasher{}.AddRange(d_neg, d_neg + 3).hash());

  // volatile pointer must use element-wise fallback.
  volatile uint8_t vbuf[4] = {1, 2, 3, 4};
  uint8_t nbuf[4] = {1, 2, 3, 4};
  Hasher h_vol;
  h_vol.AddRange(vbuf, vbuf + 4);
  Hasher h_manual;
  for (int i = 0; i < 4; ++i) h_manual.Add(nbuf[i]);
  EXPECT_EQ(h_manual.hash(), h_vol.hash());

  // std::vector<bool> (proxy iterator, non-contiguous).
  std::vector<bool> vb{true, false, true, true};
  Hasher h_vb;
  h_vb.AddRange(vb.begin(), vb.end());
  Hasher h_vb_manual;
  for (bool b : vb) h_vb_manual.Add(b);
  EXPECT_EQ(h_vb_manual.hash(), h_vb.hash());

  // std::list<uint8_t> (non-contiguous).
  std::list<uint8_t> lst{10, 20, 30, 40};
  Hasher h_lst;
  h_lst.AddRange(lst.begin(), lst.end());
  Hasher h_lst_manual;
  for (uint8_t x : lst) h_lst_manual.Add(x);
  EXPECT_EQ(h_lst_manual.hash(), h_lst.hash());

  // Minimal non-contiguous iterator without iterator_traits.
  Hasher h_min;
  h_min.AddRange(MinimalInputIter<uint8_t>(nbuf),
                 MinimalInputIter<uint8_t>(nbuf + 4));
  EXPECT_EQ(h_manual.hash(), h_min.hash());

  // No-padding struct with custom ADL hash_value ignoring a field.
  NoPaddingAdlStruct s1[] = {{1, 100}, {2, 200}};
  NoPaddingAdlStruct s2[] = {{1, 999}, {2, 888}};
  EXPECT_EQ(Hasher{}.AddRange(s1, s1 + 2).hash(),
            Hasher{}.AddRange(s2, s2 + 2).hash());

  // Enum with custom ADL hash_value mapping distinct enumerators equally.
  CustomHashEnum e1[] = {CustomHashEnum::kAliasA, CustomHashEnum::kOther};
  CustomHashEnum e2[] = {CustomHashEnum::kAliasB, CustomHashEnum::kOther};
  EXPECT_EQ(Hasher{}.AddRange(e1, e1 + 2).hash(),
            Hasher{}.AddRange(e2, e2 + 2).hash());
}

}  // namespace base
}  // namespace v8
