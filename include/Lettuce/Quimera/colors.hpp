/*
Created by @PieroCastillo on 2026-07-23
*/
#ifndef LETTUCE_QUIMERA_COLORS_HPP
#define LETTUCE_QUIMERA_COLORS_HPP

#include "../Core/basicTypes.hpp"

using namespace Lettuce::Core;

namespace Lettuce::Quimera::Colors
{
    constexpr auto Transparent = float4(0.0f, 0.0f, 0.0f, 0.0f);

    constexpr auto AliceBlue = float4(0.941f, 0.973f, 1.000f, 1.0f);
    constexpr auto AntiqueWhite = float4(0.980f, 0.922f, 0.843f, 1.0f);
    constexpr auto Aqua = float4(0.000f, 1.000f, 1.000f, 1.0f);
    constexpr auto Aquamarine = float4(0.498f, 1.000f, 0.831f, 1.0f);
    constexpr auto Azure = float4(0.941f, 1.000f, 1.000f, 1.0f);
    constexpr auto Beige = float4(0.961f, 0.961f, 0.863f, 1.0f);
    constexpr auto Black = float4(0.000f, 0.000f, 0.000f, 1.0f);
    constexpr auto Blue = float4(0.000f, 0.000f, 1.000f, 1.0f);
    constexpr auto BlueViolet = float4(0.541f, 0.169f, 0.886f, 1.0f);
    constexpr auto Brown = float4(0.647f, 0.165f, 0.165f, 1.0f);

    constexpr auto Chartreuse = float4(0.498f, 1.000f, 0.000f, 1.0f);
    constexpr auto Chocolate = float4(0.824f, 0.412f, 0.118f, 1.0f);
    constexpr auto Coral = float4(1.000f, 0.498f, 0.314f, 1.0f);
    constexpr auto Crimson = float4(0.863f, 0.078f, 0.235f, 1.0f);
    constexpr auto Cyan = float4(0.000f, 1.000f, 1.000f, 1.0f);
    constexpr auto DarkBlue = float4(0.000f, 0.000f, 0.545f, 1.0f);
    constexpr auto DarkGreen = float4(0.000f, 0.392f, 0.000f, 1.0f);
    constexpr auto DarkOrange = float4(1.000f, 0.549f, 0.000f, 1.0f);
    constexpr auto DarkRed = float4(0.545f, 0.000f, 0.000f, 1.0f);
    constexpr auto DarkViolet = float4(0.580f, 0.000f, 0.827f, 1.0f);

    constexpr auto Gold = float4(1.000f, 0.843f, 0.000f, 1.0f);
    constexpr auto Gray = float4(0.502f, 0.502f, 0.502f, 1.0f);
    constexpr auto Green = float4(0.000f, 0.502f, 0.000f, 1.0f);
    constexpr auto GreenYellow = float4(0.678f, 1.000f, 0.184f, 1.0f);
    constexpr auto HotPink = float4(1.000f, 0.412f, 0.706f, 1.0f);
    constexpr auto Indigo = float4(0.294f, 0.000f, 0.510f, 1.0f);
    constexpr auto Ivory = float4(1.000f, 1.000f, 0.941f, 1.0f);
    constexpr auto Khaki = float4(0.941f, 0.902f, 0.549f, 1.0f);
    constexpr auto Lavender = float4(0.902f, 0.902f, 0.980f, 1.0f);
    constexpr auto Lime = float4(0.196f, 0.804f, 0.196f, 1.0f);

    constexpr auto Magenta = float4(1.000f, 0.000f, 1.000f, 1.0f);
    constexpr auto Maroon = float4(0.502f, 0.000f, 0.000f, 1.0f);
    constexpr auto Navy = float4(0.000f, 0.000f, 0.502f, 1.0f);
    constexpr auto Olive = float4(0.502f, 0.502f, 0.000f, 1.0f);
    constexpr auto Orange = float4(1.000f, 0.647f, 0.000f, 1.0f);
    constexpr auto Orchid = float4(0.855f, 0.439f, 0.839f, 1.0f);
    constexpr auto Pink = float4(1.000f, 0.753f, 0.796f, 1.0f);
    constexpr auto Plum = float4(0.867f, 0.627f, 0.867f, 1.0f);
    constexpr auto Purple = float4(0.502f, 0.000f, 0.502f, 1.0f);

    constexpr auto Red = float4(1.000f, 0.000f, 0.000f, 1.0f);
    constexpr auto Salmon = float4(0.980f, 0.502f, 0.447f, 1.0f);
    constexpr auto Silver = float4(0.753f, 0.753f, 0.753f, 1.0f);
    constexpr auto SlateBlue = float4(0.416f, 0.353f, 0.804f, 1.0f);
    constexpr auto SpringGreen = float4(0.000f, 1.000f, 0.498f, 1.0f);
    constexpr auto SteelBlue = float4(0.275f, 0.510f, 0.706f, 1.0f);
    constexpr auto Tan = float4(0.824f, 0.706f, 0.549f, 1.0f);
    constexpr auto Teal = float4(0.000f, 0.502f, 0.502f, 1.0f);
    constexpr auto Tomato = float4(1.000f, 0.388f, 0.278f, 1.0f);
    constexpr auto Turquoise = float4(0.251f, 0.878f, 0.816f, 1.0f);
    constexpr auto Violet = float4(0.933f, 0.510f, 0.933f, 1.0f);
    constexpr auto Wheat = float4(0.961f, 0.871f, 0.702f, 1.0f);
    constexpr auto White = float4(1.000f, 1.000f, 1.000f, 1.0f);
    constexpr auto Yellow = float4(1.000f, 1.000f, 0.000f, 1.0f);

    // Neutral - Light to Dark
    constexpr auto Neutral0   = float4(0.984f, 0.984f, 0.984f, 1.0f);
    constexpr auto Neutral5   = float4(0.961f, 0.965f, 0.969f, 1.0f);
    constexpr auto Neutral10  = float4(0.929f, 0.933f, 0.941f, 1.0f);
    constexpr auto Neutral20  = float4(0.871f, 0.878f, 0.886f, 1.0f);
    constexpr auto Neutral30  = float4(0.761f, 0.773f, 0.788f, 1.0f);
    constexpr auto Neutral40  = float4(0.612f, 0.627f, 0.647f, 1.0f);
    constexpr auto Neutral50  = float4(0.478f, 0.494f, 0.514f, 1.0f);
    constexpr auto Neutral60  = float4(0.365f, 0.380f, 0.400f, 1.0f);
    constexpr auto Neutral70  = float4(0.255f, 0.267f, 0.286f, 1.0f);
    constexpr auto Neutral80  = float4(0.165f, 0.176f, 0.192f, 1.0f);
    constexpr auto Neutral90  = float4(0.098f, 0.106f, 0.118f, 1.0f);
    constexpr auto Neutral100 = float4(0.055f, 0.059f, 0.067f, 1.0f);
};
#endif // LETTUCE_QUIMERA_COLORS_HPP