#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <utility>

namespace MidiFlux
{

/** A short list with fixed storage, safe to build on the audio thread. Items past the capacity are dropped. */
template <typename Type, size_t Capacity>
class FixedVector
{
public:
    FixedVector() = default;
    FixedVector(std::initializer_list<Type> values) { for (const auto& v : values) push_back(v); }

    void push_back(const Type& value) noexcept
    {
        if (count < Capacity)
            items[count++] = value;
    }

    void clear() noexcept { count = 0; }
    void resize(size_t newSize) noexcept { count = std::min(newSize, Capacity); }
    bool empty() const noexcept { return count == 0; }
    size_t size() const noexcept { return count; }

    Type& operator[](size_t i) noexcept { return items[i]; }
    const Type& operator[](size_t i) const noexcept { return items[i]; }

    Type* begin() noexcept { return items.data(); }
    Type* end() noexcept { return items.data() + count; }
    const Type* begin() const noexcept { return items.data(); }
    const Type* end() const noexcept { return items.data() + count; }

private:
    std::array<Type, Capacity> items {};
    size_t count = 0;
};

/** What a block remembers about each held key, with the parts of the std::unordered_map interface the
    blocks use but no memory allocation. The key is (channel << 8) | note number. */
template <typename Value, size_t Capacity = 512>
class HeldNoteMap
{
public:
    using Entry = std::pair<int, Value>;

    Entry* begin() noexcept { return entries.data(); }
    Entry* end() noexcept { return entries.data() + count; }

    Entry* find(int key) noexcept
    {
        return std::find_if(begin(), end(), [key](const Entry& e) { return e.first == key; });
    }

    /** Finds or adds the entry for a key. If the map is full the newest entry is replaced. */
    Value& operator[](int key) noexcept
    {
        auto* entry = find(key);
        if (entry == end())
        {
            if (count < Capacity)
                ++count;
            entry = entries.data() + (count - 1);
            *entry = Entry { key, Value {} };
        }
        return entry->second;
    }

    void erase(Entry* entry) noexcept
    {
        *entry = entries[--count];
    }

    void clear() noexcept { count = 0; }

private:
    std::array<Entry, Capacity> entries {};
    size_t count = 0;
};

} // namespace MidiFlux
