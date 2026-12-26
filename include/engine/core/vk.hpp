/*
Vulkan primitives.
*/

#pragma once

#include "vulkan.h"

#ifndef DONT_CHECK_VK_RESULT
extern std::string _sChkLastFileLine;
#define CHECK_VK_RES(x) { _sChkLastFileLine = std::string(__FILE__) + ':' + std::to_string(__LINE__); VkResult _result = x; if(_result != VK_SUCCESS) { LOG_ERROR("{}:{}: Failed to {}: {}.", __FILE__, __LINE__, #x, string_VkResult(_result)); /* LOG_WARN("Aborting..."); abort(); */ } _sChkLastFileLine.append(" <out of date>"); }
#else
#define CHECK_VK_RES(x) x
#endif

#include <unordered_set>
#include <vector>
#include <optional>
#include <map>
#include <set>

#include "spirv_reflect.h"

#include "engine/core/ECS.hpp"
#include "engine/io/Filesystem.hpp"

namespace egn::vk {

/// @brief Creates The instance, device, allocator.
struct InstanceCreateInfo {
    /// The name of the application.
    std::string appName;

    /// Vulkan api version,
    uint32_t version = VK_API_VERSION_1_3;

    /// A list of required layers.
    std::vector<char const *> layers;

    /// A list of required instance extensions.
    std::vector<char const *> instanceExtensions;

    VkDebugUtilsMessageSeverityFlagsEXT messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                                                          VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;

    /// Leave VK_NULL_HANDLE for default callback.
    PFN_vkDebugUtilsMessengerCallbackEXT debugCallbackOverride = VK_NULL_HANDLE;
};
struct DeviceCreateInfo {
    /// The surface handle. Leave null for offscreen rendering.
    VkSurfaceKHR surface = VK_NULL_HANDLE;

    /// A list of required device extensions. VK_KHR_SWAPCHAIN_EXTENSION_NAME is implicitly included if offscreen is not true.
    std::vector<char const *> deviceExtensions;

    /// A list of required queues. Present queue is searched for implicitly.
    std::vector<VkQueueFlagBits> queues = { VK_QUEUE_GRAPHICS_BIT, VK_QUEUE_COMPUTE_BIT };

    /// Required device features. No need to set sType of pNext
    struct DeviceFeatures {
        VkPhysicalDeviceFeatures features;
        VkPhysicalDeviceVulkan11Features vulkan11;
        VkPhysicalDeviceVulkan12Features vulkan12;
        VkPhysicalDeviceVulkan13Features vulkan13;
        VkPhysicalDeviceVulkan14Features vulkan14;
    } deviceFeatures;

    /// The allocator create flags.
    VmaAllocatorCreateFlags allocatorFlags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT;
};

/// @brief Add necessary extensions and layers to enable validation layers.
inline void enableValidationLayers(InstanceCreateInfo &info) {
    info.layers.emplace_back("VK_LAYER_KHRONOS_validation");
    info.instanceExtensions.emplace_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
}

struct QueueFamilies {
    VkDevice device;
    std::unordered_map<VkQueueFlagBits, uint32_t> indices;
    std::optional<uint32_t> presentQueue;

    SparseSet<VkDeviceQueueCreateInfo> deviceCreateInfo;
    std::unordered_set<uint32_t> uniqueFamilies;
    uint32_t count = 0;

    /// @brief Get the queue from a queue family
    /// @returns VK_NULL_HANDLE if queue type is not present, a valid queue otherwise
    VkQueue getQueue(VkQueueFlagBits type, uint32_t queueIndex = 0) const;
};
struct Instance {
    uint32_t version = VK_API_VERSION_1_3;
    bool valid = false;

    VkInstance instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT debugMessenger = VK_NULL_HANDLE;

    std::vector<char const *> enabledInstanceExtensions; /// A list of enabled instance extensions.
    std::vector<char const *> enabledLayers; /// A list of enabled layers.
};
struct Device {
    bool valid = false; /// Indicates that the initialization went successfully.

    std::vector<char const *> enabledDeviceExtensions; /// A list of enabled device extensions.
    QueueFamilies queueFamilies;

    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    VmaAllocator vma = VK_NULL_HANDLE;
};

Instance createInstance(InstanceCreateInfo info);
Device createDevice(Instance const &instance, DeviceCreateInfo info);

struct SwapchainCreateInfo {
    struct AllocateInfo {
        VkDevice device = VK_NULL_HANDLE;
        VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
        VkSurfaceKHR surface = VK_NULL_HANDLE;
    } alloc;
    VkSharingMode sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    VkExtent2D size = { 0, 0 };
    VkImageUsageFlags imageUsage = 0;
    Registry *registry = nullptr;
};
struct Swapchain {
    VkSwapchainKHR swapchain;

    std::vector<Entity> images;

    VkSwapchainCreateInfoKHR createInfo;
    VkSurfaceCapabilitiesKHR capabilities;

    SwapchainCreateInfo::AllocateInfo alloc;
    VkSharingMode sharingMode = VK_SHARING_MODE_EXCLUSIVE;
};
Swapchain makeSwapchain(SwapchainCreateInfo const &ci);
void resizeSwapchain(Swapchain &swapchain, VkExtent2D size);
void destroy(Swapchain &pipeline);

struct AllocationCreateInfo {
    VkDevice device = VK_NULL_HANDLE;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    VmaAllocator allocator = VK_NULL_HANDLE;
    VmaPool pool = VK_NULL_HANDLE;
    VkMemoryAllocateFlags allocFlags = 0;
    VkMemoryPropertyFlags requiredFlags = 0;
    VkMemoryPropertyFlags preferredFlags = 0;
    VkSharingMode sharingMode = VK_SHARING_MODE_EXCLUSIVE;
};

struct BufferCreateInfo {
    VkBufferUsageFlags usage = 0;
    VkBufferCreateFlags createFlags = 0;
    AllocationCreateInfo allocInfo;

    VkDeviceSize size = 0; // In bytes

    void const *data =
        nullptr; ///< If not nullptr, appropriate memory flags are added automatically and the data is copied to mapped location. Adds appropriate flags.
    bool map = true; ///< Map the buffer to host memory persistently. Adds appropriate flags.
    std::string name = ""; ///< Debug name
};

/// @brief A buffer data allocated on the gpu
struct Buffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VmaAllocation allocation = VK_NULL_HANDLE;

    VmaAllocator allocator = VK_NULL_HANDLE;
    BufferCreateInfo createInfo;
    VkBufferCreateInfo bufferCreateInfo;
    VmaAllocationCreateInfo allocationInfo;

    VkDeviceAddress deviceAddress = 0;
    void *hostAddress = nullptr;

    bool owns = true;

    bool valid() const;
};

Buffer makeBuffer(BufferCreateInfo const &ci);
void destroy(Buffer &buffer);

template <typename T> inline Buffer makeBuffer(AllocationCreateInfo const &allocInfo, T const &obj, VkBufferUsageFlags usage) {
    return makeBuffer(BufferCreateInfo{
        .usage = usage,
        .allocInfo = allocInfo,
        .size = sizeof(T),
        .data = &obj,
    });
}
template <typename T> inline Buffer makeBuffer(AllocationCreateInfo const &allocInfo, std::vector<T> const &vec, VkBufferUsageFlags usage) {
    return makeBuffer(BufferCreateInfo{
        .usage = usage,
        .allocInfo = allocInfo,
        .size = static_cast<uint32_t>(vec.size() * sizeof(T)),
        .data = vec.data(),
    });
}

struct ImageCreateInfo {
    /// VK_IMAGE_USAGE_TRANSFER_XXX_BIT is added automatically if data is not nullptr.
    /// VK_IMAGE_USAGE_SAMPLED_BIT will create the sampler.
    VkImageUsageFlags usage = 0;
    AllocationCreateInfo allocInfo;

    // Command buffer to record transfer commands to
    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;

    struct ImageInfo {
        VkImageType imageType = VK_IMAGE_TYPE_2D;
        VkFormat format = VK_FORMAT_UNDEFINED;
        struct Dimensions {
            uint32_t width = 1;
            uint32_t height = 1;
            uint32_t depth = 1;
            uint32_t mipLevels = 1;
            uint32_t arrayLayers = 1;
            VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
        } dimensions;
        struct Sampler {
            VkSamplerCreateFlags flags = 0;
            VkFilter magFilter = VK_FILTER_NEAREST;
            VkFilter minFilter = VK_FILTER_NEAREST;
            VkSamplerMipmapMode mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
            VkSamplerAddressMode addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            VkSamplerAddressMode addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            VkSamplerAddressMode addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
            float mipLodBias = 0;
            bool anisotropyEnable = true;
            float maxAnisotropy = 8;
            bool compareEnable = false;
            VkCompareOp compareOp = VK_COMPARE_OP_NEVER;
            float minLod = 0;
            VkBorderColor borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
            struct {
                float r = 0, g = 0, b = 0, a = 0;
            } customBorderColor;
            bool unnormalizedCoordinates = false;
        } sampler;
        struct View {
            VkImageAspectFlags aspectMask = VK_IMAGE_ASPECT_NONE; ///< Leave at VK_IMAGE_ASPECT_NONE to skip view creation.
            VkImageViewType viewType = VK_IMAGE_VIEW_TYPE_2D;
        } view;
    } image;

    void const *data = nullptr;
    std::string name = ""; ///< Debug name

    inline VkImageCreateInfo getImageCreateInfo() const {
        return {
            .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
            .imageType = image.imageType,
            .format = image.format,
            .extent = { .width = image.dimensions.width, .height = image.dimensions.height, .depth = image.dimensions.depth },
            .mipLevels = image.dimensions.mipLevels,
            .arrayLayers = image.dimensions.arrayLayers,
            .samples = image.dimensions.samples,
            .tiling = VK_IMAGE_TILING_OPTIMAL,
            .usage = usage,
            .sharingMode = allocInfo.sharingMode,
            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        };
    }
    // Doesn't include custom border
    inline VkSamplerCreateInfo getSamplerCreateInfo() const {
        return {
            .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
            .flags = image.sampler.flags,
            .magFilter = image.sampler.magFilter,
            .minFilter = image.sampler.minFilter,
            .mipmapMode = image.sampler.mipmapMode,
            .addressModeU = image.sampler.addressModeU,
            .addressModeV = image.sampler.addressModeV,
            .addressModeW = image.sampler.addressModeW,
            .mipLodBias = image.sampler.mipLodBias,
            .anisotropyEnable = image.sampler.anisotropyEnable,
            .maxAnisotropy = image.sampler.maxAnisotropy,
            .compareEnable = image.sampler.compareEnable,
            .compareOp = image.sampler.compareOp,
            .minLod = image.sampler.minLod,
            .maxLod = (float) image.dimensions.mipLevels,
            .borderColor = image.sampler.borderColor,
            .unnormalizedCoordinates = image.sampler.unnormalizedCoordinates,
        };
    }
};
inline constexpr bool operator==(ImageCreateInfo::ImageInfo::Dimensions const &lhs, ImageCreateInfo::ImageInfo::Dimensions const &rhs) {
    return lhs.width == rhs.width && lhs.height == rhs.height && lhs.depth == rhs.depth && lhs.arrayLayers == rhs.arrayLayers &&
           lhs.mipLevels == rhs.mipLevels && lhs.samples == rhs.samples;
}
/// @brief The image allocated on the gpu
struct Image {
    VmaAllocation allocation = VK_NULL_HANDLE;
    VkImage image = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE; ///< A view on the entire texture in the original format.
    VkSampler sampler = VK_NULL_HANDLE;

    /// The transfer buffer.
    /// Free anytime after submitting the command buffer.
    Buffer srcBuffer;

    ImageCreateInfo createInfo;
    VmaAllocationCreateInfo allocationInfo;

    bool owns = true;

    /// @brief A small helper function that checks if necessary members handles are not null
    bool valid() const;
};

Image makeImage(ImageCreateInfo const &ci);
void destroy(Image &image);

/// @brief Insert an image memory barrier into the command buffer
inline void insertImageMemoryBarrier(VkCommandBuffer commandBuffer,
    VkImage image,
    VkAccessFlags srcAccessMask,
    VkAccessFlags dstAccessMask,
    VkImageLayout oldImageLayout,
    VkImageLayout newImageLayout,
    VkPipelineStageFlags srcStageMask,
    VkPipelineStageFlags dstStageMask,
    VkImageSubresourceRange subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 }) {
    VkImageMemoryBarrier2 barrier{ .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = srcStageMask,
        .srcAccessMask = srcAccessMask,
        .dstStageMask = dstStageMask,
        .dstAccessMask = dstAccessMask,
        .oldLayout = oldImageLayout,
        .newLayout = newImageLayout,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = image,
        .subresourceRange = subresourceRange };
    VkDependencyInfo dependency{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barrier,
    };
    vkCmdPipelineBarrier2(commandBuffer, &dependency);
}

enum class ShaderBackend { NONE = 0, GLSL, SLANG };
enum class SpirvVersion {
    SpirvVersion_1_0 = (1 << 16),
    SpirvVersion_1_1 = (1 << 16) | (1 << 8),
    SpirvVersion_1_2 = (1 << 16) | (2 << 8),
    SpirvVersion_1_3 = (1 << 16) | (3 << 8),
    SpirvVersion_1_4 = (1 << 16) | (4 << 8),
    SpirvVersion_1_5 = (1 << 16) | (5 << 8),
    SpirvVersion_1_6 = (1 << 16) | (6 << 8),
};
struct ShaderCreateInfo {
    ShaderBackend backend = ShaderBackend::NONE; ///< The source language.
    fs::IFilesystem *filesystem = nullptr; ///< Optional pointer to the filesystem containing #src and / or #bin.
    std::string
        src; ///< The path to the source. Can be empty to disable shader compilation. If src is a directory, the files inside the directory are collected as stages. The source can be split using #stage directives otherwise.
    std::string bin; ///< The path to the binary root directory. Can be empty to disable writing and collecting shader binaries.
    VkDevice device = VK_NULL_HANDLE; ///< The logical device. Leave null to not create shader modules.
    bool force = false; ///< Forcefully outdate the cached shader binaries and try to recompile.

    uint32_t targetVersion = VK_API_VERSION_1_3;
    SpirvVersion spirvVersion = SpirvVersion::SpirvVersion_1_6;
    std::vector<std::string> includeDirs; ///< Local ("") include directories. First most relevant. Source directory added implicitly.
    std::vector<std::string> systemIncludeDirs; ///< System (<>) include directories. First most relevant.
    std::vector<std::pair<std::string, std::string>> definitions; ///< Preprocessor definitions.
    bool validate = false; ///< Validate the spirv output.
    bool debugInfo = true; ///< Compile with debug info.
    bool optimize = true; ///< Optimize source as well as spirv.
    bool reflect = true; ///< Generate spirv reflection.
    bool strip = false; ///< Strip reflection and debug info.
};

/// @brief The compiled spirv program.
struct Shader {
    struct BinDescriptor {
        VkShaderStageFlagBits stage;
        std::string name = ""; ///< The name of the stage.
        std::string entry = "main";
        uint32_t binary = 0;
    };
    struct Binary {
        std::string path = "";
        std::vector<uint32_t> spirv;
        VkShaderModule module = VK_NULL_HANDLE;
        std::optional<SpvReflectShaderModule> reflection;
    };

    bool valid = false;
    std::vector<BinDescriptor> binDescriptors;
    std::vector<Binary> binaries;
    ShaderCreateInfo createInfo;
};

/// @brief Make a shader program from the file.
/// Parser splits shaders stages using #shader directive
/// #stage all will append the block to all the defined stages.
/// At the beginning of the source the the stage is implicitly "#stage all "optional stage name/label""
/// For a full list of valid stage names look into Shader.cpp
/// @returns Shader with valid flag set to true if successful.
Shader makeShader(ShaderCreateInfo const &ci);
void destroy(Shader &shader);

struct DescriptorBinding {
    uint32_t set = 0;
    uint32_t binding = 0;
    auto operator<=>(DescriptorBinding const &other) const = default;
};

struct PipelineLayoutCreateInfo {
    std::set<DescriptorBinding> dynamicDescriptors;
    std::set<DescriptorBinding> unsizedDescriptors;
    std::map<DescriptorBinding, VkDescriptorBindingFlags>
        descriptorBindingFlags; ///< Optional additional flags for descriptor bindings. VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT is set automatically.
    std::map<uint32_t, VkDescriptorSetLayoutCreateFlags> descriptorSetFlags; ///< Optional flags for descriptor sets.
    uint maxUnsizedDescriptorSize = 1024;
};
struct GraphicsPipelineCreateInfo {
    VkPipelineCreateFlags flags = 0;
    std::vector<VkDynamicState> dynamicState; ///< Dynamic state to enable.

    struct Input {
        std::vector<VkVertexInputBindingDescription> bindings;
        std::vector<VkVertexInputAttributeDescription> attributes;
        VkPrimitiveTopology topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        bool primitiveRestart = false;
    } input;
    struct Attachments {
        std::vector<VkFormat> color;
        VkFormat depth = VK_FORMAT_UNDEFINED;
        VkFormat stencil = VK_FORMAT_UNDEFINED;
    } attachments;
    struct DepthStencil {
        VkPipelineDepthStencilStateCreateFlags flags = 0;
        bool depthTestEnable = false;
        bool depthWriteEnable = false;
        VkCompareOp depthCompareOp = VK_COMPARE_OP_LESS;
        bool depthBoundsTestEnable = false;
        bool stencilTestEnable = false;
        VkStencilOpState front = { };
        VkStencilOpState back = { };
        float minDepthBounds = 0;
        float maxDepthBounds = 0;
    } depthStencil;
    struct Rasterization {
        VkPipelineRasterizationStateCreateFlags flags = 0;
        bool depthClampEnable = false;
        bool rasterizerDiscardEnable = false;
        VkPolygonMode polygonMode = VK_POLYGON_MODE_FILL;
        VkCullModeFlags cullMode = VK_CULL_MODE_NONE;
        VkFrontFace frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        bool depthBiasEnable = false;
        float depthBiasConstantFactor = 0.0f;
        float depthBiasClamp = 0.0f;
        float depthBiasSlopeFactor = 0.0f;
        float lineWidth = 1.0f;
    } rasterization;
    struct Multisample {
        VkPipelineMultisampleStateCreateFlags flags = 0;
        VkSampleCountFlagBits rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        bool sampleShadingEnable = false;
        float minSampleShading = 0.0f;
        std::vector<VkSampleMask> sampleMask = { 1 };
        bool alphaToCoverageEnable = false;
        bool alphaToOneEnable = false;
    } multisample;
    struct Viewport {
        uint32_t viewportCount = 1;
        uint32_t scissorCount = 1;
        std::vector<VkViewport> viewports;
        std::vector<VkRect2D> scissors;
    } viewport;
    struct Blending {
        bool logicOpEnable = false;
        VkLogicOp logicOp;
        std::vector<VkPipelineColorBlendAttachmentState> attachments; // If size is 1, all the attachments are filled with the first element
        struct {
            float r = 0, g = 0, b = 0, a = 0;
        } constant;
    } blending;
};
struct ComputePipelineCreateInfo {
    VkPipelineCreateFlags flags = 0;
};
struct RaytracingPipelineCreateInfo {
    VkPipelineCreateFlags flags = 0;
};

struct Reflection {
    std::unordered_map<std::string, DescriptorBinding> descriptorNames;
    std::vector<VkPipelineShaderStageCreateInfo> stages;
    std::map<uint32_t, egn::SparseSet<VkDescriptorSetLayoutBinding>> descSets;
    std::map<uint32_t, egn::SparseSet<VkDescriptorBindingFlags>> descFlags;
    std::map<DescriptorBinding, SpvReflectDescriptorBinding> descBindings;
    std::map<std::pair<uint32_t, uint32_t>, VkPushConstantRange> pushConstants;
    std::unordered_map<uint32_t, VkFormat> input;
    std::unordered_map<uint32_t, VkFormat> output;
};

/// @brief The vulkan pipeline.
// TODO: Reflection interface (query stuff idk man)
struct Pipeline {
    enum class Type { Invalid = 0, Graphics, Compute, RayTracing };
    struct Layout {
        VkPipelineLayout layout;
        SparseSet<VkDescriptorSetLayout> descLayouts;
        uint maxUnsizedDescSize = 1024;
    };

    struct DescriptorSet {
        VkDescriptorSet set;
    };
    struct DescriptorSets {
        std::vector<SparseSet<DescriptorSet>> sets;
        VkDescriptorPool pool;
        uint32_t _allocatedDescSize = 0;
    };

    Type type = Type::Invalid;
    bool valid = false;

    struct {
        PipelineLayoutCreateInfo layout;
        GraphicsPipelineCreateInfo graphics;
        ComputePipelineCreateInfo compute;
        RaytracingPipelineCreateInfo raytracing;
    } createInfo;

    VkPipeline pipeline;
    Layout layout;
    DescriptorSets descriptorSets;
    Reflection reflection;

    VkDevice device;
};
struct DescriptorAllocationInfo {
    uint numFrames = 1;
    uint unsizedDescSize = 512;
    VkDescriptorPoolCreateFlags poolFlags = 0;
};
struct DescriptorWrite {
    uint32_t dstSet = 0;
    uint32_t dstBinding = 0;
    uint32_t dstArrayElement = 0;

    // One of
    std::vector<VkDescriptorImageInfo> imageInfo;
    std::vector<VkDescriptorBufferInfo> bufferInfo;
    std::vector<VkBufferView> texelBufferView;

    inline uint32_t size() const {
        return std::max(imageInfo.size(), std::max(bufferInfo.size(), texelBufferView.size()));
    }
};
struct DescriptorCopy {
    uint32_t srcSet = 0;
    uint32_t srcBinding = 0;
    uint32_t srcArrayElement = 0;

    uint32_t dstSet = 0;
    uint32_t dstBinding = 0;
    uint32_t dstArrayElement = 0;

    uint32_t descriptorCount = 0;
};

/// @brief Make a pipeline based on the shader reflection and other stuff.
Pipeline makePipeline(Shader const &shader, PipelineLayoutCreateInfo layout, GraphicsPipelineCreateInfo const &ci);
/// @copydoc makePipeline
Pipeline makePipeline(Shader const &shader, PipelineLayoutCreateInfo layout, ComputePipelineCreateInfo const &ci);
/// @copydoc makePipeline
Pipeline makePipeline(Shader const &shader, PipelineLayoutCreateInfo layout, RaytracingPipelineCreateInfo const &ci);

void allocateDescriptors(vk::Pipeline &pipeline, DescriptorAllocationInfo ci = { });
bool writeDescriptors(Pipeline const &pipeline, std::vector<DescriptorWrite> const &writes, std::vector<DescriptorCopy> const &copies = {}, uint frame = 0);
bool bindDescriptorSet(VkCommandBuffer cb, Pipeline const &pipeline, uint32_t set, uint32_t frame = 0, std::vector<uint32_t> offsets = { });

void destroy(Pipeline &pipeline);

/// @brief Vulkan ring buffer
class RingBuffer {
private:
    struct Allocation {
        uint32_t head = 0;
        uint32_t size = 0;
    };
    BufferCreateInfo mCreateInfo;
    Entity mBuffer;
    std::map<uint32_t, Allocation> mAllocations;
    uint32_t mHead = 0;
    uint32_t mTail = 0;
public:
    /// @brief Construct an invalid ring buffer.
    RingBuffer() = default;
    /// @brief Construct a valid ring buffer.
    RingBuffer(Registry &reg, BufferCreateInfo createInfo);
    ~RingBuffer();
    RingBuffer(RingBuffer &&) = default;
    RingBuffer &operator=(RingBuffer &&) = default;
    RingBuffer(RingBuffer const &) = delete;
    RingBuffer &operator=(RingBuffer const &) = delete;

    inline bool valid() const {
        return mBuffer.valid();
    }
    inline RestrictedEntity<vk::Buffer> getBuffer() {
        return mBuffer;
    }
    inline RestrictedEntity<vk::Buffer> const getBuffer() const {
        return mBuffer;
    }
    inline uint32_t getHead() const {
        return mHead;
    }
    inline uint32_t getTail() const {
        return mTail;
    }

    /// @brief Acquire a chunk of a ring buffer.
    /// @param size The size of a chunk in bytes.
    /// @param index The allocation index.
    /// @param alignment The alignment of the chunk in bytes.
    /// @returns The start of the chunk.
    uint32_t request(uint32_t size, uint32_t index, uint32_t alignment = 0);

    /// @brief Free the allocation.
    /// @param index The index of the allocation.
    /// WARNING: You must free in the exact same order as requested.
    void free(uint32_t index);

    /// @brief Reallocate if needed.
    /// Place at the end of the frame.
    /// @returns True if reallocation happened, false otherwise.
    bool realloc();
};

};
;
