// standard headers
#include <cstdint>
#include <limits>
#include <vector>
#include <print>
#include <format>
#include <string_view>

// external headers
#include <volk.h>

// project headers
#include "Lettuce/Core/common.hpp"
#include "Lettuce/Core/api.hpp"
#include "Lettuce/Core/DeviceImpl.hpp"

using namespace Lettuce::Core;

constexpr std::string_view GetFaultAddressType(VkDeviceFaultAddressTypeKHR type)
{
    switch (type)
    {
    case VK_DEVICE_FAULT_ADDRESS_TYPE_NONE_KHR: return "None";
    case VK_DEVICE_FAULT_ADDRESS_TYPE_READ_INVALID_KHR:return "Read Invalid";
    case VK_DEVICE_FAULT_ADDRESS_TYPE_WRITE_INVALID_KHR: return "Write Invalid";
    case VK_DEVICE_FAULT_ADDRESS_TYPE_EXECUTE_INVALID_KHR: return "Execute Invalid";
    case VK_DEVICE_FAULT_ADDRESS_TYPE_INSTRUCTION_POINTER_UNKNOWN_KHR: return "Instruction Pointer Unknown";
    case VK_DEVICE_FAULT_ADDRESS_TYPE_INSTRUCTION_POINTER_INVALID_KHR: return "Instruction Pointer Invalid";
    case VK_DEVICE_FAULT_ADDRESS_TYPE_INSTRUCTION_POINTER_FAULT_KHR: return "Instruction Pointer Fault";
    default: return "Unknown";
    }
}

void PrintFaultAddress(std::string_view name, const VkDeviceFaultAddressInfoKHR& info)
{
    std::println("  {}:", name);
    std::println("    Type: {}", GetFaultAddressType(info.addressType));
    std::println("    Address: 0x{:016X}", info.reportedAddress);
    std::println("    Precision: {} bytes", info.addressPrecision);

    if (info.addressPrecision != 0)
    {
        const auto mask = info.addressPrecision - 1;
        const auto lower = info.reportedAddress & ~mask;
        const auto upper = info.reportedAddress | mask;

        std::println("    Possible range: [0x{:016X}, 0x{:016X}]", lower, upper);
    }
}

static void PrintFault(const VkDeviceFaultInfoKHR& fault)
{
    std::println("\n========== Vulkan Device Fault ==========");

    std::println("Group ID: {}", fault.groupId);
    std::println("Description: {}", fault.description);

    const auto flags = fault.flags;

    std::println("Flags: 0x{:08X}", static_cast<std::uint32_t>(flags));
    std::println("  Device Lost: {}", !!(flags & VK_DEVICE_FAULT_FLAG_DEVICE_LOST_KHR));
    std::println("  Memory Address: {}", !!(flags & VK_DEVICE_FAULT_FLAG_MEMORY_ADDRESS_KHR));
    std::println("  Instruction Address: {}", !!(flags & VK_DEVICE_FAULT_FLAG_INSTRUCTION_ADDRESS_KHR));
    std::println("  Vendor Information: {}", !!(flags & VK_DEVICE_FAULT_FLAG_VENDOR_KHR));
    std::println("  Watchdog Timeout: {}", !!(flags & VK_DEVICE_FAULT_FLAG_WATCHDOG_TIMEOUT_KHR));
    std::println("  Log Overflow: {}", !!(flags & VK_DEVICE_FAULT_FLAG_OVERFLOW_KHR));

    if (flags & VK_DEVICE_FAULT_FLAG_MEMORY_ADDRESS_KHR)
        PrintFaultAddress("Fault Address", fault.faultAddressInfo);

    if (flags & VK_DEVICE_FAULT_FLAG_INSTRUCTION_ADDRESS_KHR)
        PrintFaultAddress("Instruction Address", fault.instructionAddressInfo);

    if (flags & VK_DEVICE_FAULT_FLAG_VENDOR_KHR)
    {
        std::println("  Vendor Information:");
        std::println("    Description: {}", fault.vendorInfo.description);
        std::println("    Fault Code: 0x{:016X}", fault.vendorInfo.vendorFaultCode);
        std::println("    Fault Data: 0x{:016X}", fault.vendorInfo.vendorFaultData);
    }

    std::println("=========================================");
}

LettuceException::LettuceException(LettuceResult r) : std::runtime_error(resultToString(r)), result(r)
{
    printStacktrace();
}

LettuceException::LettuceException(VkResult r, Device* device) : std::runtime_error(resultToString(r)), vkResult(r)
{
    if (vkResult != VK_ERROR_DEVICE_LOST)
    {
        printStacktrace();
        return;
    }

    auto* dev = device->GetImplementation()->m_device;

    uint32_t faultCount = 0;
    auto result = vkGetDeviceFaultReportsKHR(dev, 0, &faultCount, nullptr);

    if (!(result == VK_SUCCESS && faultCount > 0))
        return;

    std::vector<VkDeviceFaultInfoKHR> faults(faultCount);

    for (auto& fault : faults)
        fault.sType = VK_STRUCTURE_TYPE_DEVICE_FAULT_INFO_KHR;

    result = vkGetDeviceFaultReportsKHR(dev, 0, &faultCount, faults.data());

    if (result == VK_SUCCESS || result == VK_INCOMPLETE)
    {
        for (uint32_t i = 0; i < faultCount; ++i)
            PrintFault(faults[i]);
    }
}

LettuceException::LettuceException(VkResult r) : std::runtime_error(resultToString(r)), vkResult(r)
{
    printStacktrace();
}

void LettuceException::printStacktrace() const
{
    std::println("[Lettuce Exception]");
    std::println(std::cerr, "Error: {}", what());
    std::println(std::cerr, "Stack trace:\n{}", std::stacktrace::current());
}

std::string LettuceException::resultToString(LettuceResult r) {
    switch (r) {
    case LettuceResult::Success: return "Success";
    case LettuceResult::OutOfDeviceMemory: return "Out of Device Memory";
    case LettuceResult::OutOfHostMemory: return "Out of Host Memory";
    case LettuceResult::OutOfBounds: return "Out of Bounds";
    case LettuceResult::AllocationFailed: return "Allocation Failed";
    case LettuceResult::DoubleFree: return "Double Free Detected";
    case LettuceResult::InvalidDevice: return "Invalid Device";
    case LettuceResult::InvalidOperation: return "Invalid Operation";
    case LettuceResult::InvalidShaderEntryPoint: return "Invalid Shader Entry Point";
    case LettuceResult::InitializationFailed: return "Initialization Failed";
    case LettuceResult::RequiredMemoryNotFound: return "Required Memory Not Found";
    case LettuceResult::ShaderReflectionFailed: return "Shader Reflection Failed";
    case LettuceResult::ShaderCompilationFailed: return "Shader Compilation Failed";
    case LettuceResult::ShaderParametersMismatch: return "Shader Parameters Mismatch";
    case LettuceResult::TypeMismatch: return "Type Mismatch";
    case LettuceResult::NotReady: return "Not Ready";
    case LettuceResult::NotFound: return "Not Found";
    case LettuceResult::Unknown: return "Unknown Error";
    }
}

std::string LettuceException::resultToString(VkResult r)
{
    switch (r)
    {
    case VK_NOT_READY: return "VK_NOT_READY";
    case VK_TIMEOUT: return "VK_TIMEOUT";
    case VK_EVENT_SET: return "VK_EVENT_SET";
    case VK_EVENT_RESET: return "VK_EVENT_RESET";
    case VK_INCOMPLETE: return "VK_INCOMPLETE";

    case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
    case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
    case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
    case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
    case VK_ERROR_MEMORY_MAP_FAILED: return "VK_ERROR_MEMORY_MAP_FAILED";
    case VK_ERROR_LAYER_NOT_PRESENT: return "VK_ERROR_LAYER_NOT_PRESENT";
    case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
    case VK_ERROR_FEATURE_NOT_PRESENT: return "VK_ERROR_FEATURE_NOT_PRESENT";
    case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
    case VK_ERROR_TOO_MANY_OBJECTS:return "VK_ERROR_TOO_MANY_OBJECTS";
    case VK_ERROR_FORMAT_NOT_SUPPORTED: return "VK_ERROR_FORMAT_NOT_SUPPORTED";
    case VK_ERROR_FRAGMENTED_POOL: return "VK_ERROR_FRAGMENTED_POOL";
    case VK_ERROR_UNKNOWN: return "VK_ERROR_UNKNOWN";

    case VK_ERROR_VALIDATION_FAILED: return "VK_ERROR_VALIDATION_FAILED";
    case VK_ERROR_OUT_OF_POOL_MEMORY: return "VK_ERROR_OUT_OF_POOL_MEMORY";
    case VK_ERROR_INVALID_EXTERNAL_HANDLE: return "VK_ERROR_INVALID_EXTERNAL_HANDLE";
    case VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS: return "VK_ERROR_INVALID_OPAQUE_CAPTURE_ADDRESS";
    case VK_ERROR_FRAGMENTATION: return "VK_ERROR_FRAGMENTATION";

    case VK_PIPELINE_COMPILE_REQUIRED: return "VK_PIPELINE_COMPILE_REQUIRED";
    case VK_ERROR_NOT_PERMITTED: return "VK_ERROR_NOT_PERMITTED";

    case VK_ERROR_SURFACE_LOST_KHR: return "VK_ERROR_SURFACE_LOST_KHR";
    case VK_ERROR_NATIVE_WINDOW_IN_USE_KHR: return "VK_ERROR_NATIVE_WINDOW_IN_USE_KHR";
    case VK_SUBOPTIMAL_KHR: return "VK_SUBOPTIMAL_KHR";
    case VK_ERROR_OUT_OF_DATE_KHR: return "VK_ERROR_OUT_OF_DATE_KHR";
    case VK_ERROR_INCOMPATIBLE_DISPLAY_KHR: return "VK_ERROR_INCOMPATIBLE_DISPLAY_KHR";

    case VK_ERROR_INVALID_SHADER_NV: return "VK_ERROR_INVALID_SHADER_NV";

    case VK_ERROR_IMAGE_USAGE_NOT_SUPPORTED_KHR:return "VK_ERROR_IMAGE_USAGE_NOT_SUPPORTED_KHR";
    case VK_ERROR_VIDEO_PICTURE_LAYOUT_NOT_SUPPORTED_KHR: return "VK_ERROR_VIDEO_PICTURE_LAYOUT_NOT_SUPPORTED_KHR";
    case VK_ERROR_VIDEO_PROFILE_OPERATION_NOT_SUPPORTED_KHR: return "VK_ERROR_VIDEO_PROFILE_OPERATION_NOT_SUPPORTED_KHR";
    case VK_ERROR_VIDEO_PROFILE_FORMAT_NOT_SUPPORTED_KHR: return "VK_ERROR_VIDEO_PROFILE_FORMAT_NOT_SUPPORTED_KHR";
    case VK_ERROR_VIDEO_PROFILE_CODEC_NOT_SUPPORTED_KHR: return "VK_ERROR_VIDEO_PROFILE_CODEC_NOT_SUPPORTED_KHR";
    case VK_ERROR_VIDEO_STD_VERSION_NOT_SUPPORTED_KHR: return "VK_ERROR_VIDEO_STD_VERSION_NOT_SUPPORTED_KHR";

    case VK_ERROR_INVALID_DRM_FORMAT_MODIFIER_PLANE_LAYOUT_EXT:return "VK_ERROR_INVALID_DRM_FORMAT_MODIFIER_PLANE_LAYOUT_EXT";
    case VK_ERROR_PRESENT_TIMING_QUEUE_FULL_EXT: return "VK_ERROR_PRESENT_TIMING_QUEUE_FULL_EXT";
    case VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT: return "VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT";

    case VK_THREAD_IDLE_KHR: return "VK_THREAD_IDLE_KHR";
    case VK_THREAD_DONE_KHR: return "VK_THREAD_DONE_KHR";
    case VK_OPERATION_DEFERRED_KHR: return "VK_OPERATION_DEFERRED_KHR";
    case VK_OPERATION_NOT_DEFERRED_KHR: return "VK_OPERATION_NOT_DEFERRED_KHR";

    case VK_ERROR_INVALID_VIDEO_STD_PARAMETERS_KHR: return "VK_ERROR_INVALID_VIDEO_STD_PARAMETERS_KHR";
    case VK_ERROR_COMPRESSION_EXHAUSTED_EXT: return "VK_ERROR_COMPRESSION_EXHAUSTED_EXT";

    case VK_INCOMPATIBLE_SHADER_BINARY_EXT: return "VK_INCOMPATIBLE_SHADER_BINARY_EXT";
    case VK_PIPELINE_BINARY_MISSING_KHR: return "VK_PIPELINE_BINARY_MISSING_KHR";
    case VK_ERROR_NOT_ENOUGH_SPACE_KHR: return "VK_ERROR_NOT_ENOUGH_SPACE_KHR";

    default:
        return "Unknown VkResult (" + std::to_string(static_cast<int32_t>(r)) + ")";
    }
}
