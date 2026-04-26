#include <algorithm>
#include <array>
#include <cstddef>
#include <iomanip>
#include <memory>
#include <new>
#include <numeric>
#include <optional>
#include <sstream>
#include <string>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "gtest/gtest.h"

#ifdef JEMALLOC
#include "jemalloc/jemalloc.h"
#endif

#include "acp/Pool.hpp"

namespace {

template <std::size_t Size>
struct Dummy {
    unsigned char data[Size];

    Dummy() {
        for (std::size_t i = 0; i < Size; ++i) {
            data[i] = 0x5a;
        }
    }

    ~Dummy() {
        for (std::size_t i = 0; i < Size; ++i) {
            data[i] = 0xa5;
        }
    }

    bool check() const {
        for (std::size_t i = 0; i < Size; ++i) {
            if (data[i] != 0x5a) {
                return false;
            }
        }
        return true;
    }
};

struct Complex {
    int a;
    char& b;
    double const c;

    Complex(int const a_, char& b_, double const c_) : a(a_), b(b_), c(c_) {}

    ~Complex() { a = -1; }
};

template <std::size_t Size, std::size_t Count>
struct Params {
    static constexpr std::size_t size  = Size;
    static constexpr std::size_t count = Count;
};

constexpr unsigned upperBinPower(std::size_t const n) {
    unsigned i = 0;
    while ((static_cast<std::size_t>(1) << i) < n) {
        ++i;
    }
    return i;
}

constexpr std::size_t getCapacity(unsigned const minPower, unsigned const maxPower, std::size_t const targetSize) {
    unsigned targetPower = upperBinPower(targetSize);
    if (targetPower < minPower) {
        targetPower = minPower;
    }
    if (targetPower > maxPower) {
        return 0;
    }
    return static_cast<std::size_t>(1) << (maxPower - targetPower);
}

constexpr std::size_t getBlockCount(unsigned const minPower, std::size_t const targetSize) {
    unsigned targetPower = upperBinPower(targetSize);
    if (targetPower <= minPower) {
        return 1;
    }
    return static_cast<std::size_t>(1) << (targetPower - minPower);
}

template <class P>
struct AllocatorTest: ::testing::Test {
    static constexpr std::size_t dummySize     = P::size * P::count;
    static constexpr unsigned maxPower         = std::max(upperBinPower(sizeof(Complex)) - 1, upperBinPower(dummySize));
    static constexpr unsigned minPower         = maxPower > 6 ? (maxPower - 6) : 1;
    static constexpr std::size_t blockCount    = static_cast<std::size_t>(1) << (maxPower - minPower);
    static constexpr std::size_t dummyCapacity = getCapacity(minPower, maxPower, P::size);
    static constexpr std::size_t complexCapacity = getCapacity(minPower, maxPower, sizeof(Complex));
    static constexpr std::size_t dummyCost       = getBlockCount(minPower, P::size);
    static constexpr std::size_t complexCost     = getBlockCount(minPower, sizeof(Complex));

    PoolAllocator alloc;

    template <class T, class... Args>
    T* create(Args&&... args) {
        auto aptr = alloc.allocate(sizeof(T));
        new (aptr) T(std::forward<Args>(args)...);
        return static_cast<T*>(aptr);
    }

    template <class T>
    void destroy(T const* ptr) {
        if (ptr) {
            ptr->~T();
            alloc.deallocate(ptr);
        }
    }

    AllocatorTest() : alloc(minPower, maxPower) {}

    using D = Dummy<P::size>;

    D* createDummy() { return create<D>(); }

    void destroyDummy(D const* ptr) { destroy(ptr); }

    Complex* createComplex(int const a, char& b, double const c) { return create<Complex>(a, b, c); }

    void destroyComplex(Complex const* ptr) { destroy(ptr); }
};

using TestedTypes = ::testing::Types<Params<1, 1>, Params<1, 24>, Params<3, 1>, Params<7, 4>, Params<7, 41>,
                                     Params<10, 20>, Params<256, 1>, Params<256, 256>>;
TYPED_TEST_SUITE(AllocatorTest, TestedTypes);

}  // anonymous namespace

TEST(BasicAllocatorTest, allocate_smallest) {
    PoolAllocator alloc(0, 2);
    void* first  = alloc.allocate(2);
    void* second = alloc.allocate(1);
    alloc.deallocate(first);
    void* third  = alloc.allocate(1);
    void* fourth = alloc.allocate(2);
    alloc.deallocate(second);
    alloc.deallocate(third);
    alloc.deallocate(fourth);
}

TYPED_TEST(AllocatorTest, single_dummy) {
    auto ptr     = this->createDummy();
    ptr->data[0] = 112;
    this->destroyDummy(ptr);
}

TYPED_TEST(AllocatorTest, single_complex) {
    char x = '@';
    if (this->complexCapacity > 0) {
        auto ptr = this->createComplex(-511, x, 0.05);
        EXPECT_EQ(-511, ptr->a);
        EXPECT_EQ('@', ptr->b);
        EXPECT_DOUBLE_EQ(0.05, ptr->c);
        this->destroyComplex(ptr);
    } else {
        EXPECT_THROW(this->createComplex(0, x, 0.01), std::bad_alloc);
    }
}

TYPED_TEST(AllocatorTest, full_dummy) {
    using Ptr = decltype(this->createDummy());
    std::vector<Ptr> ptrs;
    for (std::size_t i = 0; i < this->dummyCapacity; ++i) {
        auto ptr     = this->createDummy();
        ptr->data[0] = 199;
        ptrs.push_back(ptr);
    }
    EXPECT_THROW(this->createDummy(), std::bad_alloc);
    EXPECT_THROW(this->createDummy(), std::bad_alloc);
    for (auto ptr : ptrs) {
        EXPECT_EQ(199, ptr->data[0]);
        this->destroyDummy(ptr);
    }
    EXPECT_NO_THROW(this->destroyDummy(this->createDummy()));
}

TYPED_TEST(AllocatorTest, full_complex) {
    using Ptr = decltype(this->createComplex(1, std::declval<char&>(), 0.1));
    std::vector<Ptr> ptrs;
    char x         = 'X';
    int n          = -11;
    double const d = 1.11e-3;
    for (std::size_t i = 0; i < this->complexCapacity; ++i, --n) {
        auto ptr = this->createComplex(n, x, d);
        EXPECT_EQ(n, ptr->a);
        EXPECT_EQ(x, ptr->b);
        EXPECT_DOUBLE_EQ(d, ptr->c);
        ptrs.push_back(ptr);
    }
    if (this->complexCapacity > 0) {
        EXPECT_THROW(this->createComplex(0, x, 0.01), std::bad_alloc);
    }
    n = -11;
    for (auto ptr : ptrs) {
        EXPECT_EQ(n, ptr->a);
        EXPECT_EQ(x, ptr->b);
        EXPECT_DOUBLE_EQ(d, ptr->c);
        --n;
        this->destroyComplex(ptr);
    }
    if (this->complexCapacity > 0) {
        EXPECT_NO_THROW(this->destroyComplex(this->createComplex(0, x, 0.01)));
    }
}

TYPED_TEST(AllocatorTest, full_mixed) {
    using DPtr = decltype(this->createDummy());
    using CPtr = decltype(this->createComplex(1, std::declval<char&>(), 0.1));
    std::vector<DPtr> dPtrs;
    std::vector<CPtr> cPtrs;
    char x                = '7';
    double const d        = 0x1.4p3;
    int const n           = -113;
    unsigned char const u = 0x1F;
    std::size_t available = this->blockCount;
    dPtrs.reserve(available);
    cPtrs.reserve(available);
    while (available >= this->complexCost || available >= this->dummyCost) {
        if (available >= this->complexCost) {
            cPtrs.push_back(this->createComplex(n, x, d));
            EXPECT_DOUBLE_EQ(d, cPtrs.back()->c) << "Bad complex element";
            available -= this->complexCost;
        }
        if (available >= this->dummyCost) {
            dPtrs.push_back(this->createDummy());
            dPtrs.back()->data[0] = u;
            available -= this->dummyCost;
        }
    }
    EXPECT_TRUE(available < this->dummyCost && available < this->complexCost);
    EXPECT_THROW(this->createDummy(), std::bad_alloc);
    if (this->complexCapacity > 0) {
        EXPECT_THROW(this->createComplex(0, x, 0.01), std::bad_alloc);
    }
    std::size_t i = 0;
    for (auto ptr : cPtrs) {
        EXPECT_EQ(n, ptr->a) << "Bad " << i << " complex element";
        EXPECT_EQ(x, ptr->b) << "Bad " << i << " complex element";
        EXPECT_DOUBLE_EQ(d, ptr->c) << "Bad " << i << " complex element";
        this->destroyComplex(ptr);
        ++i;
    }
    i = 0;
    for (auto ptr : dPtrs) {
        EXPECT_EQ(u, ptr->data[0]) << "Bad " << i << " dummy element";
        this->destroyDummy(ptr);
        ++i;
    }
}

TYPED_TEST(AllocatorTest, dummy_fragmentation) {
    using DPtr = decltype(this->createDummy());
    using CPtr = decltype(this->createComplex(1, std::declval<char&>(), 0.1));
    std::vector<DPtr> dPtrs;
    dPtrs.reserve(this->dummyCapacity);
    for (std::size_t i = 0; i < this->dummyCapacity; ++i) {
        dPtrs.push_back(this->createDummy());
    }

    std::size_t freed = 0;
    for (std::size_t i = 0; i < dPtrs.size(); i += 2) {
        this->destroyDummy(dPtrs[i]);
        dPtrs[i] = nullptr;
        ++freed;
    }

    char x         = ' ';
    double const d = 0xF.Fp10;
    int n          = 0;
    std::vector<CPtr> cPtrs;
    if (this->dummyCost < this->complexCost) {
        EXPECT_THROW(this->createComplex(n, x, d), std::bad_alloc);
    } else {
        for (std::size_t i = 0; i < freed; ++i) {
            EXPECT_NO_THROW(cPtrs.push_back(this->createComplex(n, x, d)))
                << "Failed to create " << i << " out of " << freed << " complex element";
            ++n;
        }
    }

    n = 0;
    for (auto ptr : dPtrs) {
        if (ptr) {
            EXPECT_TRUE(ptr->check()) << "Bad " << n << " dummy element";
        }
        this->destroyDummy(ptr);
        ++n;
    }
    n = 0;
    for (auto ptr : cPtrs) {
        EXPECT_EQ(n, ptr->a) << "Bad " << n << " complex element";
        EXPECT_EQ(x, ptr->b) << "Bad " << n << " complex element";
        EXPECT_DOUBLE_EQ(d, ptr->c) << "Bad " << n << " complex element";
        this->destroyComplex(ptr);
        ++n;
    }
}

TYPED_TEST(AllocatorTest, dummy_defragmentation) {
    using DPtr = decltype(this->createDummy());
    using CPtr = decltype(this->createComplex(1, std::declval<char&>(), 0.1));
    std::vector<DPtr> dPtrs;
    dPtrs.reserve(this->dummyCapacity);
    for (std::size_t i = 0; i < this->dummyCapacity; ++i) {
        dPtrs.push_back(this->createDummy());
    }

    char x         = ' ';
    double const d = 0xF.Fp10;
    EXPECT_THROW(this->createComplex(0, x, d), std::bad_alloc);

    std::size_t dummyAvailable = 0;
    // for defragmentation to happen it's required
    // to free blocks in power of 2 quantities and they have
    // to occupy the same subtree;
    // we start with the first allocated block (it should be in the leftmost
    // subtree) and go by 4 dummy objects: free 4, skip 4 and so on
    std::size_t const freeBatch      = 4;
    std::size_t const complexInBatch = (this->dummyCost * freeBatch) / this->complexCost;
    std::size_t const dummyLeftover =
        (this->dummyCost * freeBatch - complexInBatch * this->complexCost) / this->dummyCost;
    std::size_t freed = 0;
    for (std::size_t i = 0; i < dPtrs.size(); i += freeBatch) {
        if ((i + freeBatch) < dPtrs.size()) {
            for (std::size_t j = 0; j < freeBatch; ++i, ++j) {
                this->destroyDummy(dPtrs[i]);
                dPtrs[i] = nullptr;
            }
            freed += complexInBatch;
            dummyAvailable += dummyLeftover;
        }
    }

    int n = 0;
    std::vector<CPtr> cPtrs;
    cPtrs.reserve(freed);
    for (std::size_t i = 0; i < freed; ++i) {
        EXPECT_NO_THROW(cPtrs.push_back(this->createComplex(n, x, d)))
            << "Failed to create " << i << " out of " << freed << " complex element";
        ++n;
    }
    EXPECT_THROW(this->createComplex(n, x, d), std::bad_alloc);
    for (std::size_t i = 0; i < dummyAvailable; ++i) {
        dPtrs.push_back(this->createDummy());
    }
    EXPECT_THROW(this->createDummy(), std::bad_alloc);

    n = 0;
    for (auto ptr : dPtrs) {
        if (ptr) {
            EXPECT_TRUE(ptr->check()) << "Bad " << n << " dummy element";
        }
        this->destroyDummy(ptr);
        ++n;
    }
    n = 0;
    for (auto ptr : cPtrs) {
        EXPECT_EQ(n, ptr->a) << "Bad " << n << " complex element";
        EXPECT_EQ(x, ptr->b) << "Bad " << n << " complex element";
        EXPECT_DOUBLE_EQ(d, ptr->c) << "Bad " << n << " complex element";
        this->destroyComplex(ptr);
        ++n;
    }
}

TYPED_TEST(AllocatorTest, complex_fragmentation) {
    using DPtr     = decltype(this->createDummy());
    using CPtr     = decltype(this->createComplex(1, std::declval<char&>(), 0.1));
    char x         = ' ';
    double const d = 0xC.EFFp4;
    int n          = 0;
    std::vector<CPtr> cPtrs;
    std::vector<DPtr> dPtrs;
    for (std::size_t i = 0; i < this->complexCapacity; ++i) {
        cPtrs.push_back(this->createComplex(n, x, d));
        ++n;
    }
    std::size_t const used = this->complexCapacity * this->complexCost;
    if (this->blockCount > used + this->dummyCost) {
        std::size_t const leftover = (this->blockCount - used) / this->dummyCost;
        for (std::size_t i = 0; i < leftover; ++i) {
            dPtrs.push_back(this->createDummy());
        }
    } else {
        EXPECT_THROW(this->createDummy(), std::bad_alloc);
    }

    std::size_t freed = 0;
    for (std::size_t i = 0; i < cPtrs.size(); i += 2) {
        this->destroyComplex(cPtrs[i]);
        cPtrs[i] = nullptr;
        ++freed;
    }
    if (this->dummyCost <= this->complexCost) {
        for (std::size_t i = 0; i < freed; ++i) {
            dPtrs.push_back(this->createDummy());
        }
    } else {
        EXPECT_THROW(this->createDummy(), std::bad_alloc);
    }

    n = 0;
    for (auto ptr : cPtrs) {
        if (ptr) {
            EXPECT_EQ(n, ptr->a);
            EXPECT_EQ(x, ptr->b);
            EXPECT_DOUBLE_EQ(d, ptr->c);
        }
        this->destroyComplex(ptr);
        ++n;
    }
    for (auto ptr : dPtrs) {
        EXPECT_TRUE(ptr->check());
        this->destroyDummy(ptr);
    }
}

#ifdef JEMALLOC
namespace {

std::size_t getCurrentSize() {
    std::size_t sz = 0;
    EXPECT_EQ(0, mallctl("thread.tcache.flush", nullptr, nullptr, nullptr, 0));
    std::uint64_t epoch = 1;
    sz                  = sizeof(epoch);
    EXPECT_EQ(0, mallctl("epoch", &epoch, &sz, &epoch, sz));
    std::size_t allocated = 0;
    sz                    = sizeof(allocated);
    EXPECT_EQ(0, mallctl("stats.allocated", &allocated, &sz, nullptr, 0));
    return allocated;
}

}  // anonymous namespace

TEST(MemoryRequirements, check) {
    auto const before = getCurrentSize();
    {
        PoolAllocator alloc(4,
                            12);  // min block is 16 bytes, total size is 4096 bytes
        std::size_t const capacity = 4096 / 16;
        for (std::size_t i = 0; i < capacity; ++i) {
            alloc.allocate(3);
        }
        auto const created           = getCurrentSize();
        std::size_t const blockCount = 2 * 4096 / 16 - 1;
        double const per_block       = (created - before) / (blockCount * 1.0);
        EXPECT_GE(sizeof(void*) * 7, per_block);
    }
}

#endif
