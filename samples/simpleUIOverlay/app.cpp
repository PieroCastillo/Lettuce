#include "AppCommon.hpp"

#include <filesystem>
#include <memory>
#include <print>
#include <vector>

using namespace Lettuce::Core;
using namespace Lettuce::Rendering;

GLFWwindow* window;

std::unique_ptr<Device> device;
Swapchain swapchain;
DescriptorTable descriptorTable;
CommandAllocator cmdAlloc;
CommandAllocator copyCmdAlloc;

std::unique_ptr<SceneView> scene;
std::unique_ptr<Environment::SkyboxPass> skyboxPass;
std::unique_ptr<DeferredPlus::GeometryPass> geometryPass;
std::unique_ptr<DeferredPlus::MaterialShadingPass> materialPass;

GpuUniquePtr<SceneViewData> sceneViewData;
GpuUniquePtr<uint32_t> pickInstanceData;

GpuUniquePtr<SunLightData> sunLightData;
GpuUniquePtr<SpotLightData> spotLightData;
GpuUniquePtr<CascadeShadowMapData>  shadowData;
GpuMappedVector<MaterialPBRStorage> materials;
GpuUniquePtr<MaterialShadingData> materialShadingData;

Sampler sampler;

TextureView skybox;
TextureView tDepthTarget = TextureView::Null();
TextureView tPickTexture = TextureView::Null();
TextureView tGeometryTarget = TextureView::Null();

Lettuce::Utils::FrameTimer timer;
Lettuce::Utils::Camera3DDesc camera2Desc;
Lettuce::Utils::Camera3D camera2(camera2Desc); // explicit constructor

uint32_t width = 1366;
uint32_t height = 768;
uint32_t oldFbWidth = width;
uint32_t oldFbHeight = height;
double xprev = width / 2;
double yprev = height / 2;
bool wasMousePressed = false;

enum class RebuildType {
    FirstTime,
    Loop,
    Destroy,
};

// constexpr std::string_view modelPath = "../../../../external/models/DragonAttenuation.glb";
constexpr std::string_view modelPath = "../../../../external/niagara_bistro/bistro.gltf";
constexpr std::string_view skyboxPath = "../../../../external/skyboxes/iceEnvironment.ktx2";
constexpr uint32_t depthTexHeapIdx() { return 0; }
constexpr uint32_t gbufferTexHeapIdx() { return 1; }
constexpr uint32_t skyboxTexHeapIdx() { return 2; }

void UpdateCamera2()
{
    double dt = timer.GetDeltaTime();

    double xpos, ypos;
    glfwGetCursorPos(window, &xpos, &ypos);

    bool mousePressed = GLFW_PRESS == glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT);

    bool aKeyPressed = GLFW_PRESS == glfwGetKey(window, GLFW_KEY_A) || GLFW_PRESS == glfwGetKey(window, GLFW_KEY_LEFT);
    bool wKeyPressed = GLFW_PRESS == glfwGetKey(window, GLFW_KEY_W) || GLFW_PRESS == glfwGetKey(window, GLFW_KEY_UP);
    bool sKeyPressed = GLFW_PRESS == glfwGetKey(window, GLFW_KEY_S) || GLFW_PRESS == glfwGetKey(window, GLFW_KEY_DOWN);
    bool dKeyPressed = GLFW_PRESS == glfwGetKey(window, GLFW_KEY_D) || GLFW_PRESS == glfwGetKey(window, GLFW_KEY_RIGHT);

    if (mousePressed && !wasMousePressed)
    {
        xprev = xpos;
        yprev = ypos;
    }

    if (mousePressed)
    {
        camera2.Rotate({ static_cast<float>(xpos - xprev), static_cast<float>(ypos - yprev) });
    }

    *sceneViewData = camera2.Update({ wKeyPressed,aKeyPressed,sKeyPressed, dKeyPressed,static_cast<float>(dt) });
    sceneViewData->instanceCount = scene->GetInstanceTable().size();
    sceneViewData->skyboxTextureIdx = skyboxTexHeapIdx();

    xprev = xpos;
    yprev = ypos;
    wasMousePressed = mousePressed;
}

void initLettuce()
{
    DeviceDesc deviceCI = {
        .preferDedicated = true,
        .requestValidationLayers = true,
    };
    device = std::make_unique<Device>(deviceCI);

    glfwGetFramebufferSize(window, (int*)&width, (int*)&height);
    std::println("glfw fb size: {},{}", width, height);
    swapchain = device->CreateSwapchain(GetSwapchainDesc(window));

    CommandAllocatorDesc cmdAllocDesc = {
        .queueType = QueueType::Graphics,
    };
    cmdAlloc = device->CreateCommandAllocator(cmdAllocDesc);

    CommandAllocatorDesc copyAllocDesc = {
        .queueType = QueueType::Copy,
    };
    copyCmdAlloc = device->CreateCommandAllocator(copyAllocDesc);
}

void rebuildTargets(RebuildType type)
{
    if (type != RebuildType::FirstTime)
    {
        device->Destroy(tDepthTarget);
        device->Destroy(tGeometryTarget);
        device->Destroy(tPickTexture);
    }

    if (type == RebuildType::Destroy)
        return;

    RenderTargetDesc pickDesc = {
        .width = width,
        .height = height,
        .type = RenderTargetType::ColorRGB_R32UInt,
        .defaultClearValue = ColorClear{},
    };
    tPickTexture = device->CreateTextureView(pickDesc);

    RenderTargetDesc geometryDesc = {
        .width = width,
        .height = height,
        .type = RenderTargetType::ColorRGBA_sRGB,
        .defaultClearValue = ColorClear{},
    };
    tGeometryTarget = device->CreateTextureView(geometryDesc);

    RenderTargetDesc depthDesc = {
        .width = width,
        .height = height,
        .type = RenderTargetType::Depth_D32,
        .defaultClearValue = DepthStencilClear{ 1.0f, 0 },
    };
    tDepthTarget = device->CreateTextureView(depthDesc);

    std::array<std::pair<uint32_t, TextureView>, 2> texDescs;
    texDescs[0] = { depthTexHeapIdx(), tDepthTarget };
    texDescs[1] = { gbufferTexHeapIdx(), tGeometryTarget };

    PushResourceDescriptorsDesc pushDesc = {
        .sampledTextures = std::span(texDescs),
        .descriptorTable = descriptorTable,
    };
    device->PushResourceDescriptors(pushDesc);
}

void createRenderingObjects()
{
    // load buffers
    sceneViewData = GpuUniquePtr<SceneViewData>(*device);
    pickInstanceData = GpuUniquePtr<uint32_t>(*device);

    DescriptorTableDesc descriptorTableDesc = { 4,4,4 };
    descriptorTable = device->CreateDescriptorTable(descriptorTableDesc);

    rebuildTargets(RebuildType::FirstTime);

    // load pipelines
    Environment::SkyboxPassDesc skyboxDesc = {
        .device = *device,
        .descriptorTable = descriptorTable,
        .colorOutputFormat = device->GetRenderTargetFormat(swapchain),
    };
    skyboxPass = std::make_unique<Environment::SkyboxPass>(skyboxDesc);

    DeferredPlus::GeometryPassDesc geomPassDesc = {
        .device = *device,
        .descriptorTable = descriptorTable,
        .maxCulledInstances = 100000,
    };
    geometryPass = std::make_unique<DeferredPlus::GeometryPass>(geomPassDesc);

    DeferredPlus::MaterialShadingPassDesc matPassDesc = {
        .device = *device,
        .descriptorTable = descriptorTable,
        .colorOutputFormat = device->GetRenderTargetFormat(swapchain),
    };
    materialPass = std::make_unique<DeferredPlus::MaterialShadingPass>(matPassDesc);

    // load samplers
    sampler = device->CreateSampler({
        Filter::Linear, Filter::Linear, Filter::Linear,
        SamplerAddressMode::Repeat,  SamplerAddressMode::Repeat,  SamplerAddressMode::Repeat,
        1.0f, false });
}

void loadModel()
{
    auto srcs = std::vector<GeometrySource>();
    srcs.push_back(Lettuce::Utils::AssetLoader::LoadGtlfAsGeometry(device.get(), modelPath));

    SceneViewDesc sceneDesc = {
        .device = *device,
        .sources = srcs,
        .maxInstanceCount = 10000,
    };
    scene = std::make_unique<SceneView>(sceneDesc);

    sceneViewData->instanceCount = scene->GetInstanceTable().size();
    std::println("Instance Count: {}", scene->GetInstanceTable().size());
}

void loadGPUResources()
{
    sunLightData = GpuUniquePtr<SunLightData>(*device);
    spotLightData = GpuUniquePtr<SpotLightData>(*device);
    shadowData = GpuUniquePtr<CascadeShadowMapData>(*device);
    materials = GpuMappedVector<MaterialPBRStorage>(*device, 1);
    materialShadingData = GpuUniquePtr<MaterialShadingData>(*device);

    materialShadingData->depthTextureIdx = depthTexHeapIdx();
    materialShadingData->gbufferTextureIdx = gbufferTexHeapIdx();

    materials[0] = {
        .baseColor = { 0.8f, 0.8f, 0.8f, 1.0f },
        .emissive = { 0.0f, 0.0f, 0.0f },
        .metallic = 0.0f,
        .roughness = 1.0f,
    };

    // lights
    *sunLightData = {
        .direction = glm::normalize(glm::vec3(-0.5f, 0.8f, 0.4f)),
        .intensity = 5.0f,
        .color = { 1.0f, 0.95f, 0.85f },
        ._padding = 0.0f
    };

    *spotLightData = {};
    spotLightData->count = 0;

    *shadowData = {};
    shadowData->cascadeCount = 0;

    skybox = Lettuce::Utils::AssetLoader::LoadKtx2Texture(device.get(), copyCmdAlloc, skyboxPath);
    sceneViewData->skyboxTextureIdx = skyboxTexHeapIdx();

    // push texture & sampler descriptors
    std::array<std::pair<uint32_t, TextureView>, 1> texDescs;
    texDescs[0] = { skyboxTexHeapIdx(), skybox };

    std::array<std::pair<uint32_t, Sampler>, 1> samplers;
    samplers[0] = { 0, sampler };

    PushResourceDescriptorsDesc pushDesc = {
        .sampledTextures = std::span(texDescs),
        .samplers = std::span(samplers),
        .descriptorTable = descriptorTable,
    };
    device->PushResourceDescriptors(pushDesc);
}

void mainLoop()
{
    timer.Start();

    while (!glfwWindowShouldClose(window))
    {
        timer.Tick();
        UpdateCamera2();

        // not optimal, but works
        double xCursorPos, yCursorPos;
        bool isPressed = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        glfwGetCursorPos(window, &xCursorPos, &yCursorPos);
        int mode = glfwGetInputMode(window, GLFW_CURSOR);
        if (mode == GLFW_CURSOR_DISABLED)
        {
            xCursorPos = width / 2;
            yCursorPos = height / 2;
        }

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

            rebuildTargets(RebuildType::Loop);

            oldFbWidth = fbSize.width;
            oldFbHeight = fbSize.height;
        }

        device->Reset(cmdAlloc);
        auto frame = device->GetCurrentRenderTarget(swapchain);
        auto cmd = device->AllocateCommandBuffer(cmdAlloc);

        BarrierDesc bColorFrag = {
            .srcAccess = PipelineAccess::Write,
            .srcStage = PipelineStage::ColorAttachmentOutput,
            .dstAccess = PipelineAccess::Read,
            .dstStage = PipelineStage::FragmentShader,
        };

        Environment::SkyboxPassRecordDesc skyboxRec = {
            .fbWidth = fbSize.width,
            .fbHeight = fbSize.height,
            .sceneViewData = GpuSpan(sceneViewData),
            .rtColorOutput = frame,
        };

        DeferredPlus::GeometryPassRecordDesc grecord = {
            .fbWidth = fbSize.width,
            .fbHeight = fbSize.height,
            .sceneViewData = GpuSpan(sceneViewData),
            .positions = scene->GetPositionsView(),
            .normals = scene->GetNormalsView(),
            .indices = scene->GetIndicesView(),
            .clusters = scene->GetClustersView(),
            .meshes = scene->GetMeshesView(),
            .culledInstances = scene->GetInstanceTable(),
            .rtColorOutput = tGeometryTarget,
            .rtDepth = tDepthTarget,
            .rtPick = tPickTexture,
            .clearColorOutput = true,
        };

        DeferredPlus::MaterialShadingPassRecordDesc materialRec = {
            .fbWidth = fbSize.width,
            .fbHeight = fbSize.height,
            .sceneViewData = GpuSpan(sceneViewData),
            .materialShadingData = GpuSpan(materialShadingData),
            .materialStorage = GpuSpan(materials),
            .sunLightData = GpuSpan(sunLightData),
            .spotLightData = GpuSpan(spotLightData),
            .cascadeShadowMapData = GpuSpan(shadowData),
            .rtColorOutput = frame,
            .rtDepth = tDepthTarget,
            .rtPick = tPickTexture,
        };

        skyboxPass->Record(cmd, skyboxRec);
        geometryPass->Record(cmd, grecord);
        cmd.Barrier({ bColorFrag });
        materialPass->Record(cmd, materialRec);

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

void cleanupLettuce()
{
    device->WaitFor(QueueType::Graphics);

    device->Destroy(skybox);
    materialShadingData.reset();
    materials.reset();
    shadowData.reset();
    spotLightData.reset();
    sunLightData.reset();

    scene.reset();

    device->Destroy(sampler);
    materialPass.reset();
    geometryPass.reset();
    skyboxPass.reset();

    sceneViewData.reset();
    pickInstanceData.reset();

    rebuildTargets(RebuildType::Destroy);
    device->Destroy(descriptorTable);

    device->Destroy(copyCmdAlloc);
    device->Destroy(cmdAlloc);
    device->Destroy(swapchain);
    device.reset();
}

void initWindow()
{
    InitGlfw();
    window = glfwCreateWindow(width, height, "UI Overlay Demo", NULL, NULL);
    if (!window)
    {
        std::println("Failed to create GLFW window.");
        throw;
    }
    glfwPollEvents();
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
    loadModel();
    loadGPUResources();
    mainLoop();
    cleanupLettuce();
    cleanupWindow();
    return 0;
}