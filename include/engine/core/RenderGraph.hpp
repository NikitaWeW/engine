#pragma once

#include "engine/core/vk.hpp"
#include "engine/core/ECS.hpp"

namespace egn::rg {

class RenderPassBuilder;
class RenderGraph;

using RenderPassSetupCallback_t = void(RenderPassBuilder &builder, void *userData);

template <typename T> using RenderPassPostCompileCallbackData_t = void(RenderGraph const &result, T &passData, void *userData);
template <typename T> using RenderPassRenderCallbackData_t = void(VkCommandBuffer commandBuffer, T &passData, void *userData);

using RenderPassPostCompileCallback_t = void(RenderGraph const &result, void *userData);
using RenderPassRenderCallback_t = void(VkCommandBuffer commandBuffer, void *userData);

struct ResourceTraits {
    struct {
        VkBufferUsageFlags2 usage = 0;
        VkDeviceSize offset = 0;
        VkDeviceSize size = VK_WHOLE_SIZE;

        bool valid() const {
            return usage != 0 && size != 0;
        }
    } bufferTraits;
    struct {
        VkImageUsageFlags usage = 0;
        VkImageSubresourceRange subresourceRange = { VK_IMAGE_ASPECT_NONE, 0, 1, 0, 1 };
        VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;

        bool valid() const {
            return usage != 0 && layout != VK_IMAGE_LAYOUT_UNDEFINED;
        }
    } imageTraits;

    VkAccessFlags2 access = VK_ACCESS_NONE;
    VkPipelineStageFlags2 stages = VK_PIPELINE_STAGE_NONE;

    /// @brief If the traits are invalid, no barrier is placed.
    bool valid() const {
        return access != VK_ACCESS_NONE && stages != VK_PIPELINE_STAGE_NONE && (bufferTraits.valid() || imageTraits.valid());
    }
};
struct ResourceUsage {
    std::string name;
    ResourceTraits traits;
};
struct ResourceReadUsage : public ResourceUsage {
    /// Whether to use the resource from the previous frame.
    bool history = false;

    ResourceReadUsage() = default;
    inline ResourceReadUsage(std::string_view name, ResourceTraits const &traits, bool history = false):
        ResourceUsage(std::string(name), traits), history(history) {
    }
};

// Component (for external resources)
struct ResizeToTarget {
    glm::vec2 ratio;
};
struct RenderGraphImageCreateInfo {
    vk::ImageCreateInfo::ImageInfo imageInfo;
    /// Whether to resize the image resource to the target image.
    /// When set to true the dimensions in imageInfo may be omitted.
    bool resizeToTarget = false;
    glm::vec2 resizeRatio{ 1.0f };
};
struct RenderGraphBufferCreateInfo {
    VkDeviceSize size = 0;
};
struct RenderGraphExternalResourceInfo {
    Entity eResource;
};
// Component
// External resource don't have it.
struct RenderGraphResource { };
// Component, added to entities that were used by destroyed render graphs but themselves are not destroyed yet.
// Adding this component to the resource allows new render graphs to use it instead of allocating new ones.
struct RenderGraphUnusedResource { };

struct RenderGraphResourceCreateInfo {
    enum Type { None = 0, External, Image, Buffer } type = None;
    union {
        RenderGraphExternalResourceInfo external;
        RenderGraphImageCreateInfo image;
        RenderGraphBufferCreateInfo buffer;
    };

    RenderGraphResourceCreateInfo();
    RenderGraphResourceCreateInfo(RenderGraphExternalResourceInfo const &info);
    RenderGraphResourceCreateInfo(RenderGraphImageCreateInfo const &info);
    RenderGraphResourceCreateInfo(RenderGraphBufferCreateInfo const &info);
    RenderGraphResourceCreateInfo(RenderGraphResourceCreateInfo const &o);
    RenderGraphResourceCreateInfo(RenderGraphResourceCreateInfo &&o);
    RenderGraphResourceCreateInfo &operator=(RenderGraphResourceCreateInfo const &o);
    RenderGraphResourceCreateInfo &operator=(RenderGraphResourceCreateInfo &&o);
    ~RenderGraphResourceCreateInfo();
};
class RenderGraphResourceBuilder {
private:
    std::unordered_map<std::string, RenderGraphResourceCreateInfo> mResources;
    std::unordered_map<std::string, std::string> mAliasResources;
public:
    /// @brief Yup it adds an external resource.
    /// If a resource already exists it gets overridden.
    /// @param eResource Either valid entity containing vk::Image or vk::Buffer or invalid entity.
    /// @param keep Keeps the contents of the resource from a previous frame (whether to set the barrier layout to undefined). Image only.
    /// @returns True if the resource was added successfully.
    bool addResource(std::string const &name, RenderGraphResourceCreateInfo info);
    /// @brief Tells the builder that the @p name resource is actually @p target.
    /// Can be called multiple times. The alias source will be overriden.
    /// Can also override the physical render graph resources.
    void addAliasResource(std::string const &name, std::string const &target);

    bool contains(std::string const &name) const;

    inline std::unordered_map<std::string, RenderGraphResourceCreateInfo> const &getResources() const {
        return mResources;
    }
    inline std::unordered_map<std::string, std::string> const &getAliasResources() const {
        return mAliasResources;
    }
};

class RenderGraphBuilder;
namespace _impl {
    struct RenderGraphImpl;
    bool setupRenderGraph(::egn::rg::RenderGraphBuilder const &, void *, RenderGraphImpl &);
}

class RenderPassBuilder {
private:
    std::vector<ResourceReadUsage> mReads;
    std::vector<ResourceUsage> mWrites;
    std::vector<std::string> mExplicitDependencies;

    RenderGraphResourceBuilder *mResourceBuilder = nullptr;
public:
    RenderPassBuilder(RenderGraphResourceBuilder *resourceBuilder);
    RenderGraphResourceBuilder *resource();
    inline RenderGraphResourceBuilder *operator->() {
        return resource();
    }

    void addResourceRead(ResourceReadUsage const &resource);
    void addResourceWrite(ResourceUsage const &resource);
    /// @brief Tells the builder that the pass must be executed only after passName.
    void addExplicitDependency(std::string_view passName);

    std::vector<ResourceReadUsage> const &getReads() const;
    std::vector<ResourceUsage> const &getWrites() const;
    std::vector<std::string> const &getExplicitDependencies() const;
};

/// @brief Type erased RenderPassStorage for storing the pass data struct and the callbacks.
class IRenderPassStorage {
public:
    virtual ~IRenderPassStorage() = default;
    virtual void setup(RenderPassBuilder &builder, void *data = nullptr) = 0;
    virtual void postCompile(RenderGraph const &res, void *data = nullptr) = 0;
    virtual void render(VkCommandBuffer cb, void *data = nullptr) = 0;

    virtual void const *data() const = 0;
    virtual void *data() = 0;
    virtual size_t dataSize() = 0;

    virtual IRenderPassStorage *clone() = 0;
};
template <typename T> class RenderPassStorage : public IRenderPassStorage {
private:
    T mData;
    std::function<RenderPassSetupCallback_t> mSetupCallback;
    std::function<RenderPassPostCompileCallbackData_t<T>> mPostCompileCallback;
    std::function<RenderPassRenderCallbackData_t<T>> mRenderCallback;
public:
    RenderPassStorage() = default;
    // clang-format off
    template<typename... Args>
    inline explicit RenderPassStorage(
        std::function<RenderPassSetupCallback_t>          setupCallback,
        std::function<RenderPassPostCompileCallbackData_t<T>> postCompileCallback,
        std::function<RenderPassRenderCallbackData_t<T>>      renderCallback,
        Args...                                           args
    ):  mData(std::forward<Args>(args)...),
        mSetupCallback(setupCallback),
        mPostCompileCallback(postCompileCallback),
        mRenderCallback(renderCallback) {}
    // clang-format on

    inline void setup(RenderPassBuilder &builder, void *data) override {
        mSetupCallback(builder, data);
    }
    inline void postCompile(RenderGraph const &res, void *data) override {
        mPostCompileCallback(res, mData, data);
    }
    inline void render(VkCommandBuffer cb, void *data) override {
        mRenderCallback(cb, mData, data);
    }
    inline IRenderPassStorage *clone() override {
        return new RenderPassStorage<T>(*this);
    }
    inline void const *data() const override {
        return &mData;
    }
    inline void *data() override {
        return &mData;
    }
    inline size_t dataSize() override {
        return sizeof(T);
    }
};
template <> class RenderPassStorage<void> : public IRenderPassStorage {
private:
    std::function<RenderPassSetupCallback_t> mSetupCallback;
    std::function<RenderPassPostCompileCallback_t> mPostCompileCallback;
    std::function<RenderPassRenderCallback_t> mRenderCallback;
public:
    RenderPassStorage() = default;
    // clang-format off
    inline explicit RenderPassStorage(
        std::function<RenderPassSetupCallback_t>       setupCallback,
        std::function<RenderPassPostCompileCallback_t> postCompileCallback,
        std::function<RenderPassRenderCallback_t>      renderCallback
    ): mSetupCallback(setupCallback),
       mPostCompileCallback(postCompileCallback),
       mRenderCallback(renderCallback) {}
    // clang-format on

    inline void setup(RenderPassBuilder &builder, void *data) override {
        mSetupCallback(builder, data);
    }
    inline void postCompile(RenderGraph const &res, void *data) override {
        mPostCompileCallback(res, data);
    }
    inline void render(VkCommandBuffer cb, void *data) override {
        mRenderCallback(cb, data);
    }
    inline IRenderPassStorage *clone() override {
        return new RenderPassStorage(*this);
    }
    inline void const *data() const override {
        return nullptr;
    }
    inline void *data() override {
        return nullptr;
    }
    inline size_t dataSize() override {
        return 0;
    }
};

struct Barrier {
    struct Scope {
        VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
        VkImageUsageFlags imageUsage = 0;
        VkBufferUsageFlags2 bufferUsage = 0;

        uint32_t queueIndex = VK_QUEUE_FAMILY_IGNORED;
        VkAccessFlags2 access = VK_ACCESS_2_NONE;
        VkPipelineStageFlags2 stages = VK_PIPELINE_STAGE_2_NONE;

        auto operator<=>(Scope const &) const = default;
    };
    struct Subrange {
        VkImageSubresourceRange imageSubresourceRange = { };
        VkDeviceSize bufferOffset = 0;
        VkDeviceSize bufferSize = 0;
    };

    std::string resource;
    Scope src;
    Scope dst;
    Subrange subrange;

    inline VkImageMemoryBarrier2 getImageBarrier(RestrictedEntity<vk::Image> eResource) const {
        auto const &image = eResource.get<vk::Image>();
        return {
            .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = src.stages,
            .srcAccessMask = src.access,
            .dstStageMask = dst.stages,
            .dstAccessMask = dst.access,
            .oldLayout = src.layout,
            .newLayout = dst.layout,
            .srcQueueFamilyIndex = src.queueIndex,
            .dstQueueFamilyIndex = dst.queueIndex,
            .image = image.image,
            .subresourceRange = subrange.imageSubresourceRange,
        };
    }
    inline VkBufferMemoryBarrier2 getBufferBarrier(RestrictedEntity<vk::Buffer> eResource) const {
        auto const &buffer = eResource.get<vk::Buffer>();
        return {
            .sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2,
            .srcStageMask = src.stages,
            .srcAccessMask = src.access,
            .dstStageMask = dst.stages,
            .dstAccessMask = dst.access,
            .srcQueueFamilyIndex = src.queueIndex,
            .dstQueueFamilyIndex = dst.queueIndex,
            .buffer = buffer.buffer,
            .offset = subrange.bufferOffset,
            .size = subrange.bufferSize,
        };
    }
};
struct RenderPass {
    std::string name;
    uint index = 0; // In the pass stack
    std::vector<ResourceReadUsage> reads;
    std::vector<ResourceUsage> writes;
    std::vector<std::string> explicitPassDependencies;
    std::vector<std::string> explicitPassDependents;
    std::vector<Barrier> barriers;
    VkQueueFlagBits queue;
    std::unique_ptr<IRenderPassStorage> storage;
};

class RenderGraphBuilder {
public:
    struct Pass {
        std::string name;
        VkQueueFlagBits queue;
        std::unique_ptr<IRenderPassStorage> storage;
    };
private:
    std::vector<std::string> passOrder;
    std::unordered_map<std::string, Pass> passes;
    std::optional<vk::AllocationCreateInfo> allocInfo;
    std::optional<vk::QueueFamilies> queueFamilies;
    RenderGraphResourceBuilder mResources;
    Registry *reg = nullptr;
    friend bool ::egn::rg::_impl::setupRenderGraph(RenderGraphBuilder const &, void *, _impl::RenderGraphImpl &);
public:
    RenderGraphBuilder() = default;
    RenderGraphBuilder(RenderGraphBuilder const &) = delete;
    RenderGraphBuilder &operator=(RenderGraphBuilder const &) = delete;
    RenderGraphBuilder(RenderGraphBuilder &&) = default;
    RenderGraphBuilder &operator=(RenderGraphBuilder &&) = default;
    ~RenderGraphBuilder() = default;

    inline RenderGraphResourceBuilder &resource() {
        return mResources;
    }

    /// @brief Required for allocating stuff (optional)
    /// If not called only RenderPassBuilder::addExternalResource is allowed!
    void setAllocInfo(vk::AllocationCreateInfo const &allocInfo, Registry &reg);

    /// @brief Required for barrier placement (not optional)
    void setQueueFamilies(vk::QueueFamilies const &queueFamilies);

    /// makePass can be used for better syntax.
    bool addPass(Pass &&pass);

    bool removePass(std::string const &name);
    void clear();
};

struct RenderGraphResourceUsage {
    struct Read {
        // Into the used vector
        int32_t index = -1;
        bool history = false;
    };
    struct Write {
        int32_t index = -1;
    };

    // Indices in the pass stack
    uint lifetimeBegin = std::numeric_limits<uint>::max();
    uint lifetimeEnd = 0;

    // Sorted chronologically
    std::vector<ResourceUsage> used;

    std::vector<Read> read;
    Write written;
};
struct RenderGraphResourceInfo {
    std::string name;

    uint32_t physicalResourceId = 0;
    RenderGraphResourceCreateInfo ci;

    std::vector<std::string> aliased;
    RenderGraphResourceUsage usage;
};
struct AliasResourceInfo {
    std::string name;
    std::string target; // May be another alias.
    std::string realTarget; // Is definitely not an alias.

    RenderGraphResourceUsage usage;
};
struct PhysicalResourceInfo {
    uint32_t index = 0;
    Entity resource;
    // Without the aliases, sorted chronologically
    std::vector<std::string> used;
};

/// @brief Executable render graph.
class RenderGraph {
private:
    struct _impl::RenderGraphImpl *mImpl = nullptr;
public:
    RenderGraph(_impl::RenderGraphImpl *data = nullptr); // data could be nullptr for invalid render graphs.
    RenderGraph(RenderGraph const &) = delete;
    RenderGraph &operator=(RenderGraph const &) = delete;
    RenderGraph(RenderGraph &&);
    RenderGraph &operator=(RenderGraph &&);
    ~RenderGraph();

    /// @brief Returns true of the render graph is valid.
    bool valid() const;

    /// @brief Set the external resource's physical resource.
    /// Overrides the previous resource entity if called multiple times.
    /// Automatically re-assigns physical resource id.
    bool setResource(std::string const &name, Entity eResource);

    /// @brief Sets the resource behind all the aliased resources.
    /// Overrides the previous resource entity if called multiple times.
    /// Does not re-assign the physical resource id's.
    bool setResource(uint32_t const &id, Entity eResource);

    /// @brief Returns all resources used by this render graph (not aliases).
    std::unordered_map<std::string, RenderGraphResourceInfo> const &getResources() const;

    /// @brief Returns all alias resources used by this render graph.
    std::unordered_map<std::string, AliasResourceInfo> const &getAliasResources() const;

    /// @brief Returns all physical resources.
    std::unordered_map<uint32_t, PhysicalResourceInfo> const &getPhysicalResources() const;

    /// @brief Get the render pass information.
    RenderPass const *getPass(std::string const &name) const;

    /// @brief Get the execution order of the passes
    std::vector<std::string> const &getPassStack() const;

    /// @brief Helper for getting the physical resource by its alias
    inline Entity getResource(std::string const &name) const {
        uint32_t id = 0;
        if(getAliasResources().contains(name)) {
            id = getResources().at(getAliasResources().at(name).realTarget).physicalResourceId;
        } else if(getResources().contains(name)) {
            id = getResources().at(name).physicalResourceId;
        }

        return id ? getPhysicalResources().at(id).resource : INVALID_ENTITY;
    }
};

/// @brief Duh.
RenderGraph buildRenderGraph(RenderGraphBuilder const &builder, void *userData = nullptr);

struct GraphvizSettings {
    std::vector<std::string> graphAttributes = { "beautify=true", "nodesep=0.5", "ranksep=0.5", "rankdir=TB" };
    std::vector<std::string> nodeAttributes = { };
    std::vector<std::string> edgeAttributes = { "stype=solid", "constraint=true", "arrowhead=normal" };
};

/// @brief Generate a DOT graph.
/// @param indent If indent is nonnegative, then elements will be pretty-printed with that indent level.
/// An indent level of 0 will only insert newlines. -1 (the default) selects the most compact representation.
std::string dumpGraphviz(RenderGraph const &graph, int indent = -1, GraphvizSettings settings = { });

// ===================================================================================

// clang-format off
template <typename Data_t, typename... Args>
inline RenderGraphBuilder::Pass makePass(
    std::string const &name, 
    VkQueueFlagBits queue, 
    std::function<RenderPassSetupCallback_t> setup,
    std::function<RenderPassPostCompileCallbackData_t<Data_t>> post, 
    std::function<RenderPassRenderCallbackData_t<Data_t>> render,
    Args... args
) {
    return RenderGraphBuilder::Pass{ 
        .name = std::string(name),
        .queue = queue,
        .storage = std::unique_ptr<IRenderPassStorage>(new RenderPassStorage<Data_t>(setup, post, render, std::forward<Args>(args)...)), 
    };
}
inline RenderGraphBuilder::Pass makePass(
    std::string const &name, 
    VkQueueFlagBits queue, 
    std::function<RenderPassSetupCallback_t> setup,
    std::function<RenderPassPostCompileCallback_t> post, 
    std::function<RenderPassRenderCallback_t> render
) {
    return RenderGraphBuilder::Pass{ 
        .name = std::string(name),
        .queue = queue,
        .storage = std::unique_ptr<IRenderPassStorage>(new RenderPassStorage<void>(setup, post, render)), 
    };
}
// clang-format on

} // namespace egn
