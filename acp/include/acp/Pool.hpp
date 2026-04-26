#ifndef ACP_POOL_HPP
#define ACP_POOL_HPP

#include <cstddef>
#include <memory>
#include <new>
#include <unordered_map>

class PoolAllocator {
public:
    PoolAllocator(std::size_t minPower, std::size_t maxPower);

    void* allocate(std::size_t size);

    void deallocate(void const* ptr);

private:
    class Tree;
    Tree* _tree;
    std::unordered_map<void const*, std::size_t> _map;
    std::size_t _n;
    std::size_t _m;
    std::unique_ptr<std::byte[]> _myPtr;
};

#endif  // ACP_POOL_HPP
