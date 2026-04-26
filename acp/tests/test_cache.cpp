#include <algorithm>
#include <iomanip>
#include <string>
#include <utility>

#include "acp/Allocator.hpp"
#include "acp/Cache.hpp"
#include "gtest/gtest.h"

namespace {

constexpr unsigned upperBinPower(std::size_t const n) {
    unsigned i = 0;
    while ((static_cast<std::size_t>(1) << i) < n) {
        ++i;
    }
    return i;
}

struct WithIntKey {
    int const key;

    WithIntKey(int const key) : key{key} {}

    bool operator==(int const otherKey) const { return key == otherKey; }
};

template <std::size_t Size>
struct StringT: WithIntKey {
    char dummyPayload[Size];
    std::string data;

    StringT(int const key) : WithIntKey(key), data(std::to_string(key)) {}

    friend std::ostream& operator<<(std::ostream& strm, StringT const& s) {
        return strm << s.key << "[" << s.data << "]";
    }
};

struct Point: WithIntKey {
    unsigned long long data = 0;
    bool marked             = false;

    static unsigned long long convertData(int const key) { return key; }

    Point(int const key) : WithIntKey(key), data(key) {}

    friend std::ostream& operator<<(std::ostream& strm, Point const& p) {
        return strm << p.key << "[" << std::hex << std::setw(16) << p.data << "]" << (p.marked ? "{*}" : "");
    }
};

template <std::size_t size>
using Size = std::integral_constant<std::size_t, size>;

template <class S>
struct SecondChanceTest: ::testing::Test {
    static constexpr std::size_t cacheSize = 13;

    Cache<int, WithIntKey, AllocatorWithPool> cache;

    using String = StringT<S::value>;

    static constexpr std::size_t biggestElement = std::max(sizeof(Point), sizeof(String));
    static constexpr std::size_t minPower       = upperBinPower(biggestElement);
    static constexpr std::size_t maxPower = upperBinPower((static_cast<std::size_t>(1) << minPower) * (cacheSize + 1));

    String& getString(int const n) { return cache.get<String>(n); }

    Point& getPoint(int const n) { return cache.get<Point>(n); }

    SecondChanceTest() : cache(cacheSize, minPower, maxPower) {}
};

using TestedTypes = ::testing::Types<Size<1>, Size<9>, Size<500>>;
TYPED_TEST_SUITE(SecondChanceTest, TestedTypes);

}  // anonymous namespace

TYPED_TEST(SecondChanceTest, empty) {
    EXPECT_TRUE(this->cache.empty());
    EXPECT_EQ(0, this->cache.size());
}

TYPED_TEST(SecondChanceTest, add_two_items) {
    auto const& s1 = this->getString(1);
    EXPECT_EQ("1", s1.data) << "Wrong item 1: " << s1;
    auto const& s2 = this->getString(2);
    EXPECT_EQ("2", s2.data) << "Wrong item 2: " << s2;
    EXPECT_FALSE(this->cache.empty());
    EXPECT_EQ(2, this->cache.size());
}

TYPED_TEST(SecondChanceTest, add_different_items) {
    auto& s1 = this->getString(111);
    EXPECT_EQ("111", s1.data) << "Wrong item 1: " << s1;
    s1.data += '@';
    auto& s2 = this->getPoint(-111);
    EXPECT_EQ(static_cast<unsigned long long>(-111), s2.data) << "Wrong item 2: " << s2;
    s2.marked = true;

    EXPECT_EQ("111@", this->getString(111).data);
    EXPECT_TRUE(this->getPoint(-111).marked);
}

TYPED_TEST(SecondChanceTest, add_full) {
    int n = -5;
    for (std::size_t i = 0; i < this->cacheSize; ++i, ++n) {
        auto& s             = this->getString(n);
        auto const expected = std::to_string(n);
        EXPECT_EQ(expected, s.data) << "Wrong item " << n << ": " << s;
        s.data += '@';
    }
    EXPECT_FALSE(this->cache.empty());
    EXPECT_EQ(this->cacheSize, this->cache.size());

    n = -5;
    for (std::size_t i = 0; i < this->cacheSize; ++i, ++n) {
        auto const& s       = this->getString(n);
        auto const expected = std::to_string(n) + '@';
        EXPECT_EQ(expected, s.data) << "Wrong item " << n << ": " << s;
    }
    EXPECT_EQ(this->cacheSize, this->cache.size());
}

TYPED_TEST(SecondChanceTest, add_full__add_new_one__not_found_first) {
    int n = 111;
    for (std::size_t i = 0; i < this->cacheSize; ++i, --n) {
        if (i % 2 != 0) {
            this->getString(n).data += '#';
        } else {
            this->getPoint(n).marked = true;
        }
    }
    {
        auto& s             = this->getString(1001);
        auto const expected = std::to_string(1001);
        EXPECT_EQ(expected, s.data) << "Wrong item 1001: " << s;
        s.data += '@';
    }
    for (int k = 0; k < 4; ++k) {
        EXPECT_EQ("1001@", this->getString(1001).data) << "Wrong item 1001";
        n = 110;
        for (std::size_t i = 1; i < this->cacheSize; ++i, --n) {
            if (i % 2 != 0) {
                auto const& s       = this->getString(n);
                auto const expected = std::to_string(n) + '#';
                EXPECT_EQ(expected, s.data) << "Wrong item " << n << ": " << s;
            } else {
                auto const& p = this->getPoint(n);
                EXPECT_TRUE(p.marked) << "Wrong item " << n << ": " << p;
            }
        }
    }
    EXPECT_FALSE(this->getPoint(111).marked);
}

TYPED_TEST(SecondChanceTest, add_full__revisit_first__add_new_one) {
    int n = 117;
    for (std::size_t i = 0; i < this->cacheSize; ++i, --n) {
        if (i % 2 != 0) {
            this->getString(n).data += '&';
        } else {
            this->getPoint(n).marked = true;
        }
    }
    EXPECT_TRUE(this->getPoint(117).marked) << "Wrong item 117";
    {
        auto& s             = this->getString(1001);
        auto const expected = std::to_string(1001);
        EXPECT_EQ(expected, s.data) << "Wrong item 1001: " << s;
        s.data += '@';
    }
    for (int k = 0; k < 4; ++k) {
        EXPECT_TRUE(this->getPoint(117).marked) << "Wrong item 117";
        EXPECT_EQ("1001@", this->getString(1001).data) << "Wrong item 1001";
        n = 115;
        for (std::size_t i = 2; i < this->cacheSize; ++i, --n) {
            if (i % 2 != 0) {
                auto const& s       = this->getString(n);
                auto const expected = std::to_string(n) + '&';
                EXPECT_EQ(expected, s.data) << "Wrong item " << n << ": " << s;
            } else {
                auto const& p = this->getPoint(n);
                EXPECT_TRUE(p.marked) << "Wrong item " << n << ": " << p;
            }
        }
    }
}

TYPED_TEST(SecondChanceTest, add_full__revisit_full__add_two_new_ones) {
    int n = 997;
    for (std::size_t i = 0; i < this->cacheSize; ++i, --n) {
        if (i % 2 != 0) {
            this->getPoint(n).marked = true;
        } else {
            this->getString(n).data += '!';
        }
    }
    ++n;
    std::size_t const fix = (this->cacheSize % 2 ? 0 : 1);
    for (std::size_t i = 0; i < this->cacheSize; ++i, ++n) {
        if ((i + fix) % 2 != 0) {
            auto const& p = this->getPoint(n);
            EXPECT_TRUE(p.marked) << "Wrong item " << n << ": " << p;
        } else {
            auto const& s       = this->getString(n);
            auto const expected = std::to_string(n) + '!';
            EXPECT_EQ(expected, s.data) << "Wrong item " << n << ": " << s;
        }
    }

    {
        auto& p = this->getPoint(1113);
        EXPECT_FALSE(p.marked) << "Wrong item 1113: " << p;
        p.marked = true;
    }
    {
        auto& s             = this->getString(-97);
        auto const expected = std::to_string(-97);
        EXPECT_EQ(expected, s.data) << "Wrong item -97: " << s;
        s.data += '_';
    }

    n = 995;
    for (std::size_t i = 2; i < this->cacheSize; ++i, --n) {
        if (i % 2 != 0) {
            auto const& p = this->getPoint(n);
            EXPECT_TRUE(p.marked) << "Wrong item " << n << ": " << p;
        } else {
            auto const& s       = this->getString(n);
            auto const expected = std::to_string(n) + '!';
            EXPECT_EQ(expected, s.data) << "Wrong item " << n << ": " << s;
        }
    }
    {
        auto const& p = this->getPoint(1113);
        EXPECT_TRUE(p.marked) << "Wrong item 1113: " << p;
    }
    {
        auto const& s       = this->getString(-97);
        auto const expected = std::to_string(-97) + '_';
        EXPECT_EQ(expected, s.data) << "Wrong item -97: " << s;
    }

    {
        auto const& s       = this->getString(997);
        auto const expected = std::to_string(997);
        EXPECT_EQ(expected, s.data) << "Wrong item 997: " << s;
    }
    {
        auto const& p = this->getPoint(996);
        EXPECT_FALSE(p.marked) << "Wrong item 996: " << p;
    }
}

TYPED_TEST(SecondChanceTest, add_full__then_revisit_half__then_add_half) {
    int n = 10000;
    for (std::size_t i = 0; i < this->cacheSize; ++i, --n) {
        auto& s             = this->getString(n);
        auto const expected = std::to_string(n);
        EXPECT_EQ(expected, s.data) << "Wrong item " << n << ": " << s;
        s.data += '@';
    }
    EXPECT_FALSE(this->cache.empty());
    EXPECT_EQ(this->cacheSize, this->cache.size());

    n = 10000;
    for (std::size_t i = 0; i < this->cacheSize / 2; ++i, n -= 2) {
        auto& s             = this->getString(n);
        auto const expected = std::to_string(n) + '@';
        EXPECT_EQ(expected, s.data) << "Wrong item " << n << ": " << s;
        s.data += '!';
    }
    EXPECT_EQ(this->cacheSize, this->cache.size());

    n = -5;
    for (std::size_t i = 0; i < this->cacheSize / 2; ++i, ++n) {
        auto& p             = this->getPoint(n);
        auto const expected = Point::convertData(n);
        EXPECT_EQ(expected, p.data) << "Wrong item " << n << ": " << p;
        EXPECT_FALSE(p.marked) << "Wrong item " << n << ": " << p;
        p.marked = true;
    }
    EXPECT_EQ(this->cacheSize, this->cache.size());

    n = 10000;
    for (std::size_t i = 0; i < this->cacheSize / 2; ++i, n -= 2) {
        auto const& s       = this->getString(n);
        auto const expected = std::to_string(n) + "@!";
        EXPECT_EQ(expected, s.data) << "Wrong item " << n << ": " << s;
    }
    n = -5;
    for (std::size_t i = 0; i < this->cacheSize / 2; ++i, ++n) {
        auto& p             = this->getPoint(n);
        auto const expected = Point::convertData(n);
        EXPECT_EQ(expected, p.data) << "Wrong item " << n << ": " << p;
        EXPECT_TRUE(p.marked) << "Wrong item " << n << ": " << p;
        p.marked = true;
    }
    EXPECT_EQ(this->cacheSize, this->cache.size());
}
