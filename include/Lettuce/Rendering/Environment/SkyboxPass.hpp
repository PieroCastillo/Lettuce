/*
Created by @PieroCastillo on 2026-12-20
*/
#ifndef LETTUCE_RENDERING_SKYBOX_PASS_HPP
#define LETTUCE_RENDERING_SKYBOX_PASS_HPP

#include "../../Core/api.hpp"
#include "../../Foundations/api.hpp"
#include "../BasePass.hpp"
#include "../types.hpp"

using namespace Lettuce::Foundations;

namespace Lettuce::Rendering::Environment
{
    struct SkyboxPassDesc
    {
        Device& device;
        DescriptorTable descriptorTable;
        Format colorOutputFormat;
    };

    struct SkyboxPassRecordDesc
    {
        uint32_t fbWidth;
        uint32_t fbHeight;
        // input
        GpuSpan<SceneViewData> sceneViewData;
        // output
        TextureView rtColorOutput;
    };

    class SkyboxPass : public BasePass
    {
    private:
        Pipeline pPass;
    public:
        SkyboxPass() noexcept = default;
        explicit SkyboxPass(const SkyboxPassDesc&);

        ~SkyboxPass();

        SkyboxPass(const SkyboxPass&) = delete;
        SkyboxPass& operator=(const SkyboxPass&) = delete;

        SkyboxPass(SkyboxPass&&) noexcept;
        SkyboxPass& operator=(SkyboxPass&&) noexcept;

        void Create(const SkyboxPassDesc&);
        void Destroy();

        void Record(CommandBuffer&, const SkyboxPassRecordDesc&);
    };
};
#endif // LETTUCE_RENDERING_SKYBOX_PASS_HPP