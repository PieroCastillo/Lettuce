#include "Lettuce/Utils/Camera3D.hpp"

using namespace Lettuce::Utils;

void Camera3D::Rotate(const RotateDesc& desc)
{
    auto yaw = glm::angleAxis(-desc.deltaX * desc.sensitivity, glm::vec3(0.0f, 1.0f, 0.0f));
    auto right = m_Orientation * glm::vec3(1.0f, 0.0f, 0.0f);
    auto pitch = glm::angleAxis(-desc.deltaY * desc.sensitivity, right);

    m_Orientation = glm::normalize(pitch * yaw * m_Orientation);
}

auto Camera3D::Update(const CameraUpdateDesc& desc) -> Lettuce::Rendering::SceneViewData
{
    constexpr float movementSpeed = 5.0f;
    float speed = movementSpeed * desc.deltaTime;

    auto forward = m_Orientation * glm::vec3(0.0f, 0.0f, -1.0f);
    auto right = m_Orientation * glm::vec3(1.0f, 0.0f, 0.0f);

    if (desc.keyW) m_Position += forward * speed;
    if (desc.keyS) m_Position -= forward * speed;
    if (desc.keyA) m_Position -= right * speed;
    if (desc.keyD) m_Position += right * speed;

    auto rotation = glm::toMat4(glm::conjugate(m_Orientation));
    auto translation = glm::translate(glm::mat4(1.0f), -m_Position);
    auto view = rotation * translation;
    auto projection = glm::perspective(glm::radians(m_FovY), m_Aspect, m_NearPlane, m_FarPlane);

    projection[1][1] *= -1.0f;

    auto viewProj = projection * view;

    Lettuce::Rendering::SceneViewData result{};
    result.viewProj = viewProj;
    result.invViewProj = glm::inverse(viewProj);
    result.cameraPosition = m_Position;
    result.cameraForward = forward;
    result.instanceCount = 0;

    auto vp = glm::transpose(viewProj);

    result.frustrumPlanes[0] = vp[3] + vp[0]; // Left
    result.frustrumPlanes[1] = vp[3] - vp[0]; // Right
    result.frustrumPlanes[2] = vp[3] + vp[1]; // Bottom
    result.frustrumPlanes[3] = vp[3] - vp[1]; // Top
    result.frustrumPlanes[4] = vp[2];         // Near (Vulkan [0, 1])
    result.frustrumPlanes[5] = vp[3] - vp[2]; // Far

    // planes normalization (optional but recommendable for AABB frustrum culling)
    for (int i = 0; i < 6; ++i)
    {
        float len = glm::length(glm::vec3(result.frustrumPlanes[i]));
        result.frustrumPlanes[i] /= len;
    }

    return result;
}

void Camera3D::SetAspect(float aspect) noexcept
{
    m_Aspect = aspect;
}