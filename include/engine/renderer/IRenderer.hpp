#pragma once
#include "engine/core/ECS.hpp"
#include "engine/core/vk.hpp"
#include <unordered_set>

namespace egn {

/// Queue index to command buffer
struct CommandBuffers {
    std::unordered_map<uint32_t, VkCommandBuffer> commandBuffers;
    std::unordered_set<uint32_t> usedCommandBuffers;
    std::unordered_map<VkQueueFlagBits, uint32_t> queueIndices;

    inline VkCommandBuffer getCommandBuffer(uint32_t queueIndex) {
        assert(commandBuffers.contains(queueIndex));
        usedCommandBuffers.emplace(queueIndex);
        return commandBuffers.at(queueIndex);
    }
    inline uint32_t getQueue(VkQueueFlagBits queue) {
        assert(queueIndices.contains(queue));
        return queueIndices.at(queue);
    }
};

/// Anyone wants to rewrite the entire renderer?
class IRenderer {
public:
    virtual ~IRenderer() = default;

    /// Prepares for the frame (update resources, etc.)
    /// @param frameIndex The index of the frame in flight, not the actual continuous frame.
    virtual void preFrame(RestrictedEntity<vk::Image> target, uint frameIndex, float dt) = 0;

    /// Records the rendering of the target given by preFrame to these command buffers.
    virtual void render(CommandBuffers &commandBuffers) = 0;
};

}
