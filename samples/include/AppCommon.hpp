/*
Created by @PieroCastillo on 2026-09-03
*/
#ifndef SAMPLES_APP_COMMON_HPP
#define SAMPLES_APP_COMMON_HPP

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <print>
#include <iostream>
#include "Lettuce/Lettuce.hpp"
#include "GLFW/glfw3.h"
#include "Console.hpp"

#if defined(WIN32_) || defined(_WIN32) || defined(WIN32)
#define GLFW_EXPOSE_NATIVE_WIN32
#include <windows.h>
#undef CreateFont
#elifdef __linux__
#define GLFW_EXPOSE_NATIVE_WAYLAND
#include <wayland-client.h>
#endif
#include "GLFW/glfw3native.h"

using Clock = std::chrono::steady_clock;
constexpr float PI = std::numbers::pi_v<float>;
constexpr auto TransparentTargetColorClear = ColorClear{ { 0, 0, 0, 0 } };
constexpr auto DefaultTargetColorClear = ColorClear{ { 0.5f, 0.5f, 0.5f, 1 } };

float Sine(float t) { return std::sin(t); }
float Lerp(float a, float b, float t) { return a + (b - a) * t; }
float4 Lerp(float4 a, float4 b, float t) { return a + (b - a) * t; }
float NormalizeSine(float t) { return (Sine(t) + 1.0f) * 0.5f; }

struct MousePollState {
    double x = 0.0;
    double y = 0.0;
    double lastLeftPressX = 0.0;
    double lastLeftPressY = 0.0;
    bool leftDown = false;
    bool prevLeftDown = false;
};

void updateMouseFrame(GLFWwindow* window, MousePollState& mouse)
{
    glfwGetCursorPos(window, &mouse.x, &mouse.y);

    // get current state
    mouse.prevLeftDown = mouse.leftDown;
    mouse.leftDown = (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS);

    // pressed this frame
    if (mouse.leftDown && !mouse.prevLeftDown) {
        mouse.lastLeftPressX = mouse.x;
        mouse.lastLeftPressY = mouse.y;
    }
}

auto GetSwapchainDesc(GLFWwindow* window, bool backdrop = false) -> Lettuce::Core::SwapchainDesc
{
    Lettuce::Core::SwapchainDesc desc;
    desc.clipped = true;
    desc.requestAlpha = backdrop;
#if defined(WIN32_) || defined(_WIN32) || defined(WIN32)
    desc.windowPtr = glfwGetWin32Window(window);
    desc.applicationPtr = GetModuleHandle(NULL);
#elifdef __linux__
    desc.windowPtr = glfwGetWaylandWindow(window);
    desc.applicationPtr = glfwGetWaylandDisplay();
#endif
    desc.targetColor = backdrop ? TransparentTargetColorClear : DefaultTargetColorClear;
    return desc;
}

void InitGlfw()
{
    glfwSetErrorCallback([](int error, const char* description) noexcept {
        std::println(stderr, "GLFW Error ({}): {}", error, description ? description : "No Description");
        });
#ifdef __linux__
    unsetenv("GSETTINGS_SCHEMA_DIR");
    unsetenv("GTK_PATH");
    setenv("XDG_DATA_DIRS", "/usr/local/share/:/usr/share/", 1);
    glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_WAYLAND);
    glfwInitHint(GLFW_WAYLAND_LIBDECOR, GLFW_WAYLAND_PREFER_LIBDECOR);
#endif
    glfwInit();
    glfwWindowHint(GLFW_DECORATED, GLFW_TRUE);
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
    glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_TRUE);
}
#endif // SAMPLES_APP_COMMON_HPP