#include "AppCommon.hpp"

#include <memory>
#include <vector>
#include <expected>
#include <thread>
#include <chrono>
#include <print>
#include <fstream>
#include <filesystem>
#include <source_location>
#include <optional>
#include <functional>

using namespace Lettuce::Core;

GLFWwindow* window;

struct ParticleOut
{
    float color[3];
    float pos[2];
};

uint32_t width = 1366;
uint32_t height = 768;

Device device;
Swapchain swapchain;
DescriptorTable descriptorTable;
IndirectCommandList IndirectCommandList;
Pipeline cullPipeline;
Pipeline rgbPipeline;
CommandAllocator cmdAlloc;

MemoryView indirectView;
MemoryView particlesView;

void initLettuce()
{
    DeviceDesc deviceCI = {
        .preferDedicated = true,
    };
    device.Create(deviceCI);

    swapchain = device.CreateSwapchain(GetSwapchainDesc(window));

    CommandAllocatorDesc cmdAllocDesc = {
        .queueType = QueueType::Graphics,
    };
    cmdAlloc = device.CreateCommandAllocator(cmdAllocDesc);

    IndirectCommandListDesc IndirectCommandListDesc = {
        .type = IndirectType::Draw,
        .maxCount = 128,
        .userDataSize = 0,
    };
    IndirectCommandList = device.CreateIndirectCommandList(IndirectCommandListDesc);
    indirectView = device.GetIndirectCommandListView(IndirectCommandList);

    MemoryViewDesc partVwDesc = {
        .size = 128 * sizeof(ParticleOut),
    };
    particlesView = device.CreateMemoryView(partVwDesc);
}

void createRenderingObjects()
{
    auto shaders = Lettuce::Utils::AssetLoader::LoadSpirv(&device, "shaders/indirectDrawing/indirectDrawing.spv");

    DescriptorTableDesc descriptorTableDesc = { 4,4,4 };
    descriptorTable = device.CreateDescriptorTable(descriptorTableDesc);

    ComputePipelineDesc compDesc = {
        .compEntryPoint = "compMain",
        .compShaderBinary = shaders,
        .descriptorTable = descriptorTable,
    };
    cullPipeline = device.CreatePipeline(compDesc);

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
    while (!glfwWindowShouldClose(window))
    { 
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

        cmd.BindDescriptorTable(descriptorTable, PipelineBindPoint::Compute);
        cmd.BindPipeline(cullPipeline);
        PushAllocationsDesc pushDesc;
        pushDesc.allocations = std::array<PushAllocationBinding, 2>{ indirectView,  particlesView };
        pushDesc.descriptorTable = descriptorTable;
        cmd.PushAllocations(pushDesc);
        cmd.Dispatch(8, 1, 1);

        BarrierDesc compVertBarrier[] = { {
            .srcAccess = PipelineAccess::Write,
            .srcStage = PipelineStage::ComputeShader,
            .dstAccess = PipelineAccess::Read,
            .dstStage = PipelineStage::DrawIndirect,
        }, };
        cmd.Barrier(compVertBarrier);

        AttachmentDesc colorAttachment[1] = {
            {
                .renderTarget = frame,
                .loadOp = LoadOp::Clear,
            }
        };
        RenderPassDesc renderPassDesc = {
            .width = fbSize.width,
            .height = fbSize.height,
            .colorAttachments = std::span(colorAttachment),
            .presentAttachmentIdx = 0,
        };
        cmd.BeginRendering(renderPassDesc);
        cmd.BindDescriptorTable(descriptorTable, PipelineBindPoint::Graphics);
        cmd.BindPipeline(rgbPipeline);
        cmd.PushAllocations(pushDesc);
        ExecuteIndirectDesc execIndirectDesc = {
            .IndirectCommandList = IndirectCommandList,
            .maxDrawCount = 128,
        };
        cmd.ExecuteIndirect(execIndirectDesc);
        cmd.EndRendering();

        std::array<std::span<CommandBuffer>, 1> cmds = { std::span(&cmd, 1) };

        CommandBufferSubmitDesc submitDesc = {
            .queueType = QueueType::Graphics,
            .commandBuffers = std::span(cmds),
            .presentSwapchain = swapchain,
        };
        device.Submit(submitDesc);
        device.WaitFor(QueueType::Graphics);

        device.DisplayFrame(swapchain);
        glfwPollEvents();
    }
}

void cleanupLettuce()
{
    device.WaitFor(QueueType::Graphics);

    device.Destroy(particlesView);
    device.Destroy(rgbPipeline);
    device.Destroy(cullPipeline);
    device.Destroy(descriptorTable);

    device.Destroy(IndirectCommandList);
    device.Destroy(cmdAlloc);
    device.Destroy(swapchain);
    device.Destroy();
}

void initWindow()
{
    InitGlfw();
    window = glfwCreateWindow(width, height, "My Lettuce Window", NULL, NULL);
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
    createRenderingObjects();
    mainLoop();
    cleanupLettuce();
    cleanupWindow();
    return 0;
}