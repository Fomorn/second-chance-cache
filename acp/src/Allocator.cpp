#include "../include/acp/Allocator.hpp"

AllocatorWithPool::AllocatorWithPool(std::size_t const minPower, std::size_t const maxPower)
    : PoolAllocator(minPower, maxPower) {}