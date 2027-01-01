#include "AppCommon.hpp"

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include <algorithm>
#include <atomic>
#include <bit>
#include <filesystem>
#include <fstream>
#include <memory>
#include <print>
#include <string>
#include <system_error>
#include <vector>

using namespace Lettuce::Core;
using namespace Lettuce::Quimera;

GLFWwindow* window;

uint32_t width = 1366;
uint32_t height = 768;
uint32_t oldFbWidth = width;
uint32_t oldFbHeight = height;
MousePollState mouseState = {};

std::unique_ptr<Device> device;
std::unique_ptr<Surface> surface;
std::unique_ptr<SurfacePass> surfacePass;

Swapchain swapchain;
CommandAllocator cmdAlloc;
TextureView tDepthTarget;
TextureView tPickTarget;

Layout squareLayout;
Layout circleLayout;
Layout roundRectLayout;
Layout revealShapeLayout;
Geometry square;
Geometry circle;
Geometry roundRect;
Brush redBrush;
Brush blueBrush;
Brush yellowBrush;
Brush revealBackgroundBrush;
Brush revealStrokeBrush;

Font fontFiraCode;
std::vector<Layout> textBaseLayouts;
Brush whiteBrush;
std::vector<Glyph> textGlyphs;

void draw2dScene(uint32_t fbWidth, uint32_t fbHeight)
{
    static const auto startTime = Clock::now();

    const float t = std::chrono::duration<float>(Clock::now() - startTime).count();

    const float w = static_cast<float>(fbWidth);
    const float h = static_cast<float>(fbHeight);

    // Update phase
    surface->Update(squareLayout, LayoutProperties::Position, { w * 0.5f + 180.0f * Sine(t * 1.2f), h * 0.3f, 0, 0 });
    surface->Update(circleLayout, LayoutProperties::Position, { w * 0.5f, h * 0.5f + 100.0f * Sine(t * 1.5f), 0, 0 });
    surface->Update(roundRectLayout, LayoutProperties::Position, { w * 0.5f + 120.0f * Sine(t * 0.8f), h * 0.7f, 0, 0 });

    surface->Update(redBrush, SolidColorBrushProperties::Color, Lerp(float4{ 0.1f, 0.3f, 1.0f, 1.0f }, float4{ 1.0f, 0.2f, 0.1f, 1.0f }, NormalizeSine(t * 0.7f)));

    for (size_t i = 0; i < textBaseLayouts.size(); ++i)
    {
        const float offset = static_cast<float>(i) * 0.4f;

        auto offX = 40.0f + 30.0f * Sine(t + offset);
        auto offY = 50.0f + static_cast<float>(i) * 35.0f;
        surface->Update(textBaseLayouts[i], LayoutProperties::Position, { offX, offY,0, 0 });
    }

    surface->EmitDraw(4, square, blueBrush, squareLayout);
    surface->EmitDraw(3, circle, redBrush, circleLayout);
    surface->EmitDraw(2, roundRect, yellowBrush, roundRectLayout);
    surface->EmitDrawOutline(5, 10, roundRect, redBrush, roundRectLayout);
    surface->EmitDraw(6, roundRect, revealBackgroundBrush, revealShapeLayout);
    surface->EmitDrawOutline(6, 6, roundRect, revealStrokeBrush, revealShapeLayout);
    for (auto baseLayout : textBaseLayouts)
        surface->EmitDraw(2, textGlyphs, whiteBrush, baseLayout);

    // text outline
    surface->EmitDrawOutline(1, 5, textGlyphs, redBrush, textBaseLayouts.back());
}

void create2dResources()
{
    LayoutDesc layoutDesc = {};

    layoutDesc.position = { 300, 300 };
    layoutDesc.scale = { 300, 300 };
    squareLayout = surface->CreateLayout(layoutDesc);

    layoutDesc.position = { 520, 150 };
    layoutDesc.scale = { 300, 300 };
    circleLayout = surface->CreateLayout(layoutDesc);

    layoutDesc.position = { 600, 420 };
    layoutDesc.scale = { 250, 150 };
    roundRectLayout = surface->CreateLayout(layoutDesc);

    layoutDesc.position = { 400, 420 };
    layoutDesc.scale = { 200, 200 };
    revealShapeLayout = surface->CreateLayout(layoutDesc);

    ImplicitGeometryDesc squareData = {};
    square = surface->CreateGeometry(squareData);

    ImplicitGeometryDesc circleData = {
        0.5, 0.5,0.5, 0.5,
    };
    circle = surface->CreateGeometry(circleData);

    ImplicitGeometryDesc yellowRoundRectData = {
        0.1, 0.1, 0.1, 0.1,
    };
    roundRect = surface->CreateGeometry(yellowRoundRectData);

    redBrush = surface->CreateBrush({ .color = Colors::Red });
    blueBrush = surface->CreateBrush({ .color = Colors::Blue });
    yellowBrush = surface->CreateBrush({ .color = Colors::Yellow });
    revealBackgroundBrush = surface->CreateBrush({ .baseColor = Colors::Neutral20, .revealColor = Colors::Neutral40, .radius = 90});
    revealStrokeBrush = surface->CreateBrush({ .baseColor = Colors::Neutral30, .revealColor = Colors::Neutral50, .radius = 120});

    // prepare for copy ops
    auto copyCmdAlloc = device->CreateCommandAllocator({ QueueType::Copy });

    // read font
    std::filesystem::path fontPath = "../../../../samples/assets/FiraCode-Regular.ttf";

    std::ifstream fontFile(fontPath, std::ios::binary | std::ios::ate);
    if (!fontFile) throw std::runtime_error(fontPath.string() + " does not exist");

    auto size = fontFile.tellg();
    auto fontData = std::vector<uint8_t>(size);

    fontFile.seekg(0);
    fontFile.read((char*)fontData.data(), size);

    fontFiraCode = surface->CreateFont({ fontData });
    textGlyphs = Lettuce::Utils::GlyphLoader::ShapeText(surface.get(), fontFiraCode, "hello world!  abd xyz qwerty ===>");

    // load utf8 symbols
    auto alphabetGlyphsIDs = std::vector<uint32_t>();
    for (const auto& g : textGlyphs)
        alphabetGlyphsIDs.push_back(g.glyphID);

    surface->LoadGlyphs(copyCmdAlloc, fontFiraCode, alphabetGlyphsIDs);

    textBaseLayouts.resize(4);

    layoutDesc.position = { 200, 300 };
    layoutDesc.scale = { 14, 14 };
    textBaseLayouts[0] = surface->CreateLayout(layoutDesc); // little

    layoutDesc.position = { 200, 400 };
    layoutDesc.scale = { 28, 28 };
    textBaseLayouts[1] = surface->CreateLayout(layoutDesc); // medium

    layoutDesc.position = { 200, 500 };
    layoutDesc.scale = { 40, 40 };
    textBaseLayouts[2] = surface->CreateLayout(layoutDesc); // big

    layoutDesc.position = { 200, 620 };
    layoutDesc.scale = { 40, 40 };
    textBaseLayouts[3] = surface->CreateLayout(layoutDesc); // outline text

    whiteBrush = surface->CreateBrush({ .color = Colors::White });

    device->Destroy(copyCmdAlloc);

    std::println("glyph count: {}", textGlyphs.size());
    for (const auto& g : textGlyphs)
    {
        std::println("glyphID: {}, relOffX: {}, relOffY: {}", g.glyphID, std::bit_cast<float>(g.offsetX), std::bit_cast<float>(g.offsetY));
    }
}

void cleanup2dResources()
{
    surface->Destroy(fontFiraCode);
}

void mainLoop()
{
    while (!glfwWindowShouldClose(window))
    {
        updateMouseFrame(window, mouseState);
        glfwGetFramebufferSize(window, (int*)&width, (int*)&height);

        if (width == 0 || height == 0)
        {
            glfwWaitEvents();
            continue;
        }

        auto fbSize = device->NextFrame(swapchain, width, height);

        if (fbSize.width != oldFbWidth || fbSize.height != oldFbHeight) [[unlikely]]
        {
            device->WaitFor(QueueType::Graphics);
            device->Destroy(tDepthTarget);

            RenderTargetDesc depthDesc = {
                .width = width,
                .height = height,
                .type = RenderTargetType::Depth_D32,
                .defaultClearValue = DepthStencilClear{ 1.0f, 0 },
            };
            tDepthTarget = device->CreateTextureView(depthDesc);

            if (tPickTarget.generation != 0)
                device->Destroy(tPickTarget);

            RenderTargetDesc pickDesc = {
                .width = width,
                .height = height,
                .type = RenderTargetType::ColorRGB_R32UInt,
                .defaultClearValue = ColorClear{},
            };
            tPickTarget = device->CreateTextureView(pickDesc);

            oldFbWidth = fbSize.width;
            oldFbHeight = fbSize.height;
        }

        draw2dScene(fbSize.width, fbSize.height);

        device->Reset(cmdAlloc);
        auto frame = device->GetCurrentRenderTarget(swapchain);
        auto cmd = device->AllocateCommandBuffer(cmdAlloc);

        SurfacePassRecordDesc record2d = {
            .rtColorOutput = frame,
            .rtDepth = tDepthTarget,
            .rtPick = tPickTarget,
            .renderArea = { 0, 0, fbSize.width, fbSize.height },
            .rtLoadOp = LoadOp::Clear,
            .currentMousePos = { mouseState.x, mouseState.y },
            .lastPressedMousePos = { mouseState.lastLeftPressX, mouseState.lastLeftPressY },
        };
        surfacePass->Record(cmd, record2d);

        std::array<std::span<CommandBuffer>, 1> cmds = { std::span(&cmd, 1) };

        CommandBufferSubmitDesc submitDesc = {
            .queueType = QueueType::Graphics,
            .commandBuffers = std::span(cmds),
            .presentSwapchain = swapchain,
        };

        device->Submit(submitDesc);
        device->DisplayFrame(swapchain);
        device->WaitFor(QueueType::Graphics);

        glfwPollEvents();
    }
}

void initWindow()
{
    InitGlfw();
    window = glfwCreateWindow(width, height, "Lettuce Quimera 2D Test", NULL, NULL);
}
void cleanupWindow()
{
    glfwDestroyWindow(window);
    glfwTerminate();
}

void initLettuce()
{
    DeviceDesc deviceCI = {
        .preferDedicated = true,
    };
    device = std::make_unique<Device>(deviceCI);

    swapchain = device->CreateSwapchain(GetSwapchainDesc(window));

    SurfaceDesc surfaceCI = {
        .device = *device,
        .maxImplicitGeometries = 10000,
        .maxGlyphInstances = 10000,
        .maxBrushes = 10000,
        .maxDrawCommands = 10000,
        .colorOutputFormat = device->GetRenderTargetFormat(swapchain),
    };
    surface = std::make_unique<Surface>(surfaceCI);

    CommandAllocatorDesc cmdAllocDesc = {
        .queueType = QueueType::Graphics,
    };
    cmdAlloc = device->CreateCommandAllocator(cmdAllocDesc);

    RenderTargetDesc depthDesc = {
        .width = width,
        .height = height,
        .type = RenderTargetType::Depth_D32,
        .defaultClearValue = DepthStencilClear{ 1.0f, 0 },
    };
    tDepthTarget = device->CreateTextureView(depthDesc);

    RenderTargetDesc pickDesc = {
        .width = width,
        .height = height,
        .type = RenderTargetType::ColorRGB_R32UInt,
        .defaultClearValue = ColorClear{},
    };
    tPickTarget = device->CreateTextureView(pickDesc);

    surfacePass = std::make_unique<SurfacePass>(*surface);
}

void cleanupLettuce()
{
    surface.reset();
    device->Destroy(tDepthTarget);
    device->Destroy(tPickTarget);
    device->Destroy(cmdAlloc);
    device->Destroy(swapchain);
    device.reset();
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    initWindow();
    initLettuce();
    create2dResources();
    mainLoop();
    device->WaitFor(QueueType::Graphics);
    cleanup2dResources();
    cleanupLettuce();
    cleanupWindow();
    return 0;
}