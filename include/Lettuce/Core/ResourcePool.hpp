#ifndef LETTUCE_CORE_RESOURCE_POOL
#define LETTUCE_CORE_RESOURCE_POOL

// standard headers
#include <atomic>
#include <cassert>
#include <cstdint>
#include <format>
#include <mutex>
#include <type_traits>
#include <utility>
#include <vector>

// helpers
#include "../helper.hpp"

namespace Lettuce::Core
{
    template<typename T>
    constexpr std::string_view getTypeName() noexcept
    {
#if defined(_MSC_VER)
        constexpr std::string_view signature = __FUNCSIG__;

        constexpr auto begin = signature.find("getTypeName<") + 12;
        constexpr auto end = signature.find(">(void)", begin);

        return signature.substr(begin, end - begin);

#elif defined(__clang__)
        constexpr std::string_view signature = __PRETTY_FUNCTION__;

        constexpr auto begin = signature.find("T = ") + 4;
        constexpr auto end = signature.find(']', begin);

        return signature.substr(begin, end - begin);

#elif defined(__GNUC__)
        constexpr std::string_view signature = __PRETTY_FUNCTION__;

        constexpr auto begin = signature.find("T = ") + 4;
        constexpr auto end = signature.find(';', begin) != std::string_view::npos
            ? signature.find(';', begin)
            : signature.find(']', begin);

        return signature.substr(begin, end - begin);

#else
        return "Unknown";
#endif
    }

    template<typename HandleT, typename ObjectT, bool MultiThread = false>
    class ResourcePool
    {
    private:
        struct NullLock
        {
            constexpr explicit NullLock(std::mutex&) noexcept {}
        };

        using PoolLock = std::conditional_t<MultiThread, std::lock_guard<std::mutex>, NullLock>;
        static constexpr std::string_view typeName = getTypeName<ObjectT>();

    public:
        HandleT allocate(ObjectT&& obj)
        {
            PoolLock lock(mutex);
            uint32_t idx;

            if (!freeList.empty())
            {
                idx = freeList.back();
                freeList.pop_back();

                objects[idx] = std::move(obj);
            }
            else
            {
                idx = static_cast<uint32_t>(objects.size());

                objects.push_back(std::move(obj));
                generations.push_back(1);
                alive.push_back(false);
            }

            alive[idx] = true;

            validCount.fetch_add(1, std::memory_order_relaxed);

            return HandleT{ idx, generations[idx] };
        }

        void release(HandleT h)
        {
            PoolLock lock(mutex);

            if (!isValidUnlocked(h))
                return;

            alive[h.index] = false;
            ++generations[h.index];
            freeList.push_back(h.index);

            validCount.fetch_sub(1, std::memory_order_relaxed);
        }

        ObjectT& get(HandleT h)
        {
            PoolLock lock(mutex);

            if (!isValidUnlocked(h))
            {
                const auto reason = getErrorReason(h);
                auto msg = std::format("[RESOURCE POOL] Invalid resource access.\n"
                    "  Type: {}\n"
                    "  Index: {}\n"
                    "  Requested generation: {}\n"
                    "  Current generation: {}\n"
                    "  Reason: {}",
                    typeName,
                    h.index,
                    h.generation,
                    h.index < generations.size() ? generations[h.index] : 0,
                    reason);

                DebugAssert(false, msg);
            }

            return objects[h.index];
        }

        bool isValid(HandleT h) const {
            PoolLock lock(mutex);

            return isValidUnlocked(h);
        }

        uint32_t getHandleCount() const noexcept {
            return validCount.load(std::memory_order_relaxed);
        }

    private:
        bool isValidUnlocked(HandleT h) const noexcept {
            return h.index < generations.size() && alive[h.index] && generations[h.index] == h.generation;
        }

        std::string_view getErrorReason(HandleT h) const noexcept
        {
            if (h.index >= generations.size())
                return "Index out of bounds (handle never allocated or invalid index)";

            if (!alive[h.index])
                return "Resource has been released";

            if (generations[h.index] != h.generation)
                return "Generation mismatch (stale handle)";

            return "Unknown";
        }

    private:
        std::vector<ObjectT> objects;
        std::vector<uint32_t> generations;
        std::vector<uint32_t> freeList;

        std::vector<bool> alive;

        std::atomic<uint32_t> validCount{ 0 };
        mutable std::mutex mutex;
    };
}
#endif // LETTUCE_CORE_RESOURCE_POOL