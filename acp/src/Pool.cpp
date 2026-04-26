#include "../include/acp/Pool.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <new>
#include <vector>

class PoolAllocator::Tree {
public:
    Tree(std::size_t n, std::size_t m) : _n{n}, _m{m} {
        for (std::size_t i = _n; i <= _m; i++) {
            _vec.emplace_back((0));
        }
        _vec[_m - _n].emplace_back(0);
    }

    std::size_t find(std::size_t power) {
        power -= _n;
        std::size_t ind = 0;
        for (std::size_t i = power; i <= _vec.size(); i++) {
            if (i == _vec.size()) {
                throw std::bad_alloc();
            }
            if (!_vec[i].empty()) {
                ind = i;
                break;
            }
        }
        std::size_t offset = _vec[ind].back();
        _vec[ind].pop_back();
        while (ind > power) {
            ind--;
            _vec[ind].emplace_back(offset + (1 << (ind + _n)));
        }
        return offset;
    }

    void ret(std::size_t offset, std::size_t power) {
        std::size_t dopel;
        if (offset % (1 << (power + 1)) == 0) {
            dopel = offset + (1 << power);
        } else {
            dopel = offset - (1 << power);
        }
        auto it = std::find(begin(_vec[power - _n]), end(_vec[power - _n]), dopel);
        if (it != end(_vec[power - _n])) {
            _vec[power - _n].erase(it, it + 1);
            ret(offset >> (power + 1) << (power + 1), power + 1);
        } else {
            _vec[power - _n].emplace_back(offset);
        }
    }

private:
    std::vector<std::vector<std::size_t>> _vec;
    std::size_t _n;
    std::size_t _m;
};

PoolAllocator::PoolAllocator(std::size_t n, std::size_t m) : _n{n}, _m{m} {
    _tree  = new Tree(_n, _m);
    _myPtr = {std::make_unique<std::byte[]>(1 << _m)};
};

void* PoolAllocator::allocate(std::size_t const size) {
    std::size_t power = ceil(std::log(size) / std::log(2));
    if (power > _m) {
        throw std::bad_alloc();
    }
    if (power < _n) {
        power = _n;
    }
    std::size_t offset = _tree->find(power);
    void const* res    = static_cast<void*>(_myPtr.get() + offset);
    _map[res]          = power;
    return static_cast<void*>(_myPtr.get() + offset);
}

void PoolAllocator::deallocate(void const* ptr) {
    auto it = _map.find(ptr);
    if (it == _map.end()) {
        throw std::bad_alloc();
    }
    std::size_t power = it->second;
    _map.erase(ptr);
    std::size_t offset = reinterpret_cast<std::size_t>(ptr) - reinterpret_cast<std::size_t>(_myPtr.get());
    // if (offset >= 1 << _m) {
    //     throw std::bad_alloc();
    // }
    // мне ваши компиляторы не дают проверять адреса(
    _tree->ret(offset, power);
}