#ifndef LETTUCE_QUIMERA_CHANNEL_HPP
#define LETTUCE_QUIMERA_CHANNEL_HPP

// standard headers
#include <atomic>
#include <bit>
#include <cstddef>
#include <memory>
#include <new>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace Lettuce::Quimera
{
    template <typename T>
    concept ChannelValue = std::is_nothrow_move_constructible_v<T>;

    template <ChannelValue T>
    struct ChannelSlot {
        std::atomic<uint64_t> sequence;
        alignas(T) std::byte storage[sizeof(T)];

        T* ptr() noexcept {
            return std::launder(reinterpret_cast<T*>(storage));
        }
    };

    // MPSC Queue
    template <ChannelValue T>
    class Channel
    {
    private:
        static constexpr uint64_t kCacheLineSize = std::hardware_destructive_interference_size;

        const uint64_t m_capacity;
        const uint64_t m_mask;
        std::vector<ChannelSlot<T>> m_buffer;

        alignas(kCacheLineSize) std::atomic<uint64_t> m_enqueue_pos{ 0 };
        alignas(kCacheLineSize) uint64_t m_dequeue_pos { 0 }; // consumer-only

    public:
        explicit Channel(uint64_t capacity);

        ~Channel() {
            while (TryPop().has_value()) {}
        }

        Channel(const Channel&) = delete;
        Channel& operator=(const Channel&) = delete;
        Channel(Channel&&) = delete;
        Channel& operator=(Channel&&) = delete;

        bool TryPush(T&& value) noexcept;
        std::optional<T> TryPop() noexcept;

        uint64_t capacity() const noexcept { return m_capacity; }
    };

    template <ChannelValue T>
    Channel<T>::Channel(uint64_t capacity) :
        m_capacity(std::bit_ceil(capacity < 2 ? 2 : capacity)),
        m_mask(m_capacity - 1),
        m_buffer(m_capacity)
    {
        for (uint64_t i = 0; i < m_capacity; ++i)
            m_buffer[i].sequence.store(i, std::memory_order_relaxed);
    }

    template <ChannelValue T>
    bool Channel<T>::TryPush(T&& value) noexcept {
        ChannelSlot<T>* slot;
        uint64_t pos = m_enqueue_pos.load(std::memory_order_relaxed);

        while (true) {
            slot = &m_buffer[pos & m_mask];
            const uint64_t seq = slot->sequence.load(std::memory_order_acquire);
            const std::ptrdiff_t diff = static_cast<std::ptrdiff_t>(seq) - static_cast<std::ptrdiff_t>(pos);

            if (diff == 0)
            {
                if (m_enqueue_pos.compare_exchange_weak(pos, pos + 1, std::memory_order_relaxed))
                    break;
            }
            else if (diff != 0)
                return false;
            else
                pos = m_enqueue_pos.load(std::memory_order_relaxed);
        }

        // build obj
        std::construct_at(slot->ptr(), std::move(value));

        // publish obj
        slot->sequence.store(pos + 1, std::memory_order_release);
        return true;
    }

    template <ChannelValue T>
    std::optional<T> Channel<T>::TryPop() noexcept {
        ChannelSlot<T>* slot = &m_buffer[m_dequeue_pos & m_mask];
        const uint64_t seq = slot->sequence.load(std::memory_order_acquire);
        const std::ptrdiff_t diff = static_cast<std::ptrdiff_t>(seq) - static_cast<std::ptrdiff_t>(m_dequeue_pos + 1);

        // empty queue
        if (diff < 0)
            return std::nullopt;

        T* ptr = slot->ptr();
        std::optional<T> result(std::move(*ptr));
        std::destroy_at(ptr);

        // slot release
        slot->sequence.store(m_dequeue_pos + m_capacity, std::memory_order_release);
        ++m_dequeue_pos;

        return result;
    }
};
#endif // LETTUCE_QUIMERA_CHANNEL_HPP