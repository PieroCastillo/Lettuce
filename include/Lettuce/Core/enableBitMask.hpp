/*
Created by @PieroCastillo on 2026-12-24
*/
#ifndef LETTUCE_CORE_ENABLE_BIT_MASK_HPP
#define LETTUCE_CORE_ENABLE_BIT_MASK_HPP

#include <type_traits>
#include <bit>
#include <utility>
#include <cstdint>

namespace Lettuce::Core
{
    template <typename E>
    struct EnableBitMaskOperators : std::false_type {};

    template <typename E>
    concept BitMaskEnum = std::is_scoped_enum_v<E> && EnableBitMaskOperators<E>::value;

    template <BitMaskEnum E>
    constexpr E operator|(E lhs, E rhs) noexcept
    {
        return static_cast<E>(std::to_underlying(lhs) | std::to_underlying(rhs));
    }

    template <BitMaskEnum E>
    constexpr E operator&(E lhs, E rhs) noexcept
    {
        return static_cast<E>(std::to_underlying(lhs) & std::to_underlying(rhs));
    }

    template <BitMaskEnum E>
    constexpr E& operator|=(E& lhs, E rhs) noexcept
    {
        lhs = lhs | rhs;
        return lhs;
    }

    template <BitMaskEnum E>
    constexpr bool HasFlag(E mask, E flag) noexcept
    {
        return (std::to_underlying(mask) & std::to_underlying(flag)) != 0;
    }
};
#endif // LETTUCE_CORE_ENABLE_BIT_MASK_HPP