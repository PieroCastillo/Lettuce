#include "AppCommon.hpp"

#include <memory>
#include <vector>
#include <expected>
#include <thread>
#include <chrono>
#include <iterator>
#include <print>
#include <format>
#include <fstream>
#include <filesystem>
#include <source_location>
#include <optional>
#include <functional>

using namespace Lettuce::Core;
using namespace Lettuce::Utils;

GLFWwindow* window;

uint32_t width = 1366;
uint32_t height = 768;

Device device;
Swapchain swapchain;
DescriptorTable descriptorTable;
Pipeline rgbPipeline;
CommandAllocator cmdAlloc;
QueryHeap query;
Lettuce::Utils::FrameTimer timer;

void initLettuce()
{
    DeviceDesc deviceCI = {
        .preferDedicated = true,
    };
    device.Create(deviceCI);

    swapchain = device.CreateSwapchain(GetSwapchainDesc(window, true));

    CommandAllocatorDesc cmdAllocDesc = {
        .queueType = QueueType::Graphics,
    };
    cmdAlloc = device.CreateCommandAllocator(cmdAllocDesc);

    QueryHeapDesc queryDesc = {
        .bindPoint = PipelineBindPoint::Graphics,
        .maxQueryCount = 1,
    };
    query = device.CreateQueryHeap(queryDesc);
}

void createRenderingObjects()
{
    auto shaders = Lettuce::Utils::AssetLoader::LoadSpirv(&device, "shaders/helloTriangle/helloTriangle.spv");

    DescriptorTableDesc descriptorTableDesc = { 4, 4, 4 };
    descriptorTable = device.CreateDescriptorTable(descriptorTableDesc);

    std::array<Format, 1> formatArr = { device.GetRenderTargetFormat(swapchain) };
    PrimitiveShadingPipelineDesc pipelineDesc = {
        .fragmentShadingRate = false,
        .vertEntryPoint = "vertexMain",
        .fragEntryPoint = "fragmentMain",
        .vertShaderBinary = shaders,
        .fragShaderBinary = shaders,
        .colorAttachmentFormats = std::span(formatArr),
        .descriptorTable = descriptorTable,
    };
    rgbPipeline = device.CreatePipeline(pipelineDesc);

    device.Destroy(shaders);
}

void mainLoop()
{
    timer.Start();
    auto accTime = 0.0f;
    while (!glfwWindowShouldClose(window))
    {
        timer.Tick();
        glfwGetFramebufferSize(window, (int*)&width, (int*)&height);

        if (width == 0 || height == 0)
        {
            glfwWaitEvents();
            continue;
        }

        auto fbSize = device.NextFrame(swapchain, width, height);

        device.Reset(cmdAlloc);
        auto frame = device.GetCurrentRenderTarget(swapchain);
        auto cmd = device.AllocateCommandBuffer(cmdAlloc);

        AttachmentDesc colorAttachment[1] = {
            {
                .renderTarget = frame,
                .loadOp = LoadOp::Clear,
            } };

        RenderPassDesc renderPassDesc = {
            .width = fbSize.width,
            .height = fbSize.height,
            .colorAttachments = std::span(colorAttachment),
            .presentAttachmentIdx = 0,
        };
        cmd.ResetQueryHeap(query);
        cmd.BeginRendering(renderPassDesc);
        cmd.BindDescriptorTable(descriptorTable, PipelineBindPoint::Graphics);
        cmd.BindPipeline(rgbPipeline);
        cmd.Draw(3, 1, QueryRecord{ query, 0 });
        cmd.EndRendering();

        std::array<std::span<CommandBuffer>, 1> cmds = { std::span(&cmd, 1) };

        CommandBufferSubmitDesc submitDesc = {
            .queueType = QueueType::Graphics,
            .commandBuffers = std::span(cmds),
            .presentSwapchain = swapchain,
        };
        device.Submit(submitDesc);
        device.DisplayFrame(swapchain);
        device.WaitFor(QueueType::Graphics);

        auto opStats = device.GetResult(query, PipelineType::PrimitiveShading, 0);
        accTime += timer.GetDeltaTime();

        if (accTime > 1.0f) {
            Console::printOnLastLines(
                "Vert shader invocations: {}\n"
                "Frag shader invocations: {}\n"
                "Clip invocations: {}\n"
                "Clip primitives: {}\n"
                "Last shader dispatch: {:.3f} ms",
                opStats.vertexShaderInvocations,
                opStats.fragmentShaderInvocations,
                opStats.clippingInvocations,
                opStats.clippingPrimitives,
                opStats.ellapsedTime * 1e-6
            );
            accTime = 0.0f;
        }

        glfwPollEvents();
    }
}

void cleanupLettuce()
{
    device.WaitFor(QueueType::Graphics);
    device.Destroy(rgbPipeline);
    device.Destroy(descriptorTable);

    device.Destroy(query);
    device.Destroy(cmdAlloc);
    device.Destroy(swapchain);
    device.Destroy();
}

void initWindow()
{
    InitGlfw();
    window = glfwCreateWindow(width, height, "My Lettuce Window", NULL, NULL);
    const auto transparent = glfwGetWindowAttrib(window, GLFW_TRANSPARENT_FRAMEBUFFER);
    std::println("GLFW transparent framebuffer: {}", transparent);
}

void cleanupWindow()
{
    glfwDestroyWindow(window);
    glfwTerminate();
}

int main()
{
    std::ios::sync_with_stdio(true);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    initWindow();
    initLettuce();
    Console::println("thread count per thread group: {}", device.QueryPreferredThreadCount());
    createRenderingObjects();
    mainLoop();
    cleanupLettuce();
    cleanupWindow();
    return 0;
}