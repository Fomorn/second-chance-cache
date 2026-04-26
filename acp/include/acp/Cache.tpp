#include <new>
#include <ostream>
#include <queue>

template <class Key, class KeyProvider, class Allocator>
template <class... AllocArgs>
Cache<Key, KeyProvider, Allocator>::Cache(std::size_t cacheSize, AllocArgs&&... allocArgs)
    : _maxSize(cacheSize), _size(0), _alloc(std::forward<AllocArgs>(allocArgs)...) {}


template <class Key, class KeyProvider, class Allocator>
std::size_t Cache<Key, KeyProvider, Allocator>::size() const { 
    return _size; 
}

template <class Key, class KeyProvider, class Allocator>
bool Cache<Key, KeyProvider, Allocator>::empty() const {
    return _size == 0; 
}

template <class Key, class KeyProvider, class Allocator>
template <class T>
T& Cache<Key, KeyProvider, Allocator>::get(Key const& key) {
    std::queue<Element> q2;
    bool found = false;
    KeyProvider* res;
    while (!_q.empty()) {            
        auto elem = _q.front(); 
        if (*elem.key == key) {
            res = elem.key;
            elem.marked = true;
            found = true;
        }
        q2.push(elem);
        _q.pop();
    }
    _q = q2;  
    if (found) {
        return *static_cast<T*>(res);
    }
    while (_size >= _maxSize) {
        auto elem = _q.front();
        _q.pop();            
        if (!elem.marked) {
            _size--;
            _alloc.template destroy<T>(static_cast<T*>(elem.key));
        } else {                
            elem.marked = false;
            _q.push(elem);  
        }         
    }
    KeyProvider* provPtr = _alloc.template create<T>(key);
    _q.push(Element(provPtr));    
    _size++;
    return *static_cast<T*>(provPtr);
}

template <class Key, class KeyProvider, class Allocator>
std::ostream& Cache<Key, KeyProvider, Allocator>::print(std::ostream& strm) const {
    return strm;
}

template <class Key, class KeyProvider, class Allocator>
struct Cache<Key, KeyProvider, Allocator>::Element {
    explicit Element(KeyProvider* key) : key{key}, marked{false} {}
    KeyProvider* key;
    bool marked;
};

