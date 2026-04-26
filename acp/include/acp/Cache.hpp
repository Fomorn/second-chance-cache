#ifndef ACP_CACHE_HPP
#define ACP_CACHE_HPP

#include <cstddef>
#include <new>
#include <ostream>
#include <queue>

template <class Key, class KeyProvider, class Allocator>
class Cache {
public:
    template <class... AllocArgs>
    Cache(std::size_t cacheSize, AllocArgs&&... allocArgs);

    std::size_t size() const;

    bool empty() const;

    template <class T>
    T& get(Key const& key);

    std::ostream& print(std::ostream& strm) const;

    friend std::ostream& operator<<(std::ostream& strm, Cache const& cache) { return cache.print(strm); }

private:
    std::size_t const _maxSize;
    std::size_t _size;
    Allocator _alloc;
    struct Element;
    std::queue<Element> _q;
};

#include "acp/Cache.tpp"
#endif  // ACP_CACHE_HPP