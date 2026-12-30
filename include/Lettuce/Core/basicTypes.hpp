/*
Created by @PieroCastillo on 2026-07-23
*/
#ifndef LETTUCE_CORE_BASIC_TYPES_HPP
#define LETTUCE_CORE_BASIC_TYPES_HPP

#include <array>
#include <cstdint>

// external libs
#include <glm/glm.hpp>

namespace Lettuce::Core
{
    using float2 = glm::vec2;
    using float3 = glm::vec3;
    using float4 = glm::vec4;
    using float3x3 = glm::mat3;
    using float4x4 = glm::mat4;
    using DeviceAddress = uint64_t;
    using HostAddress = uint8_t*;

    template<typename Tag>
    struct Handle {
        uint32_t index = 0;
        uint32_t generation = 0;

        constexpr Handle() noexcept = default;
        constexpr Handle(uint32_t index, uint32_t generation) noexcept :
            index(index),
            generation(generation)
        {
        }
        constexpr explicit Handle(uint64_t value) noexcept :
            index(static_cast<uint32_t>(value)),
            generation(static_cast<uint32_t>(value >> 32))
        {
        }

        static constexpr Handle<Tag> Null() noexcept {
            return {};
        }

        constexpr bool valid() const noexcept {
            return generation != 0;
        }

        auto operator<=>(const Handle&) const = default;

        constexpr std::array<uint32_t, 2> get() const noexcept {
            return { index, generation };
        }

        constexpr explicit operator uint64_t() const noexcept {
            return (static_cast<uint64_t>(generation) << 32) | index;
        }
    };
};
#endif // LETTUCE_CORE_BASIC_TYPES_HPP