#pragma once
#include "engine/renderer/RenderGraphRenderer.hpp"
#include "engine/renderer/ResourceManager.hpp"
#include "engine/scene/Scene.hpp"

namespace egn {

class SceneRenderer : public RenderGraphRenderer {
private:
    struct EngineRendererImpl *mImpl = nullptr;
public:
    SceneRenderer(Registry &reg, vk::Device const &device);
    SceneRenderer(SceneRenderer &&o);
    SceneRenderer &operator=(SceneRenderer &&o);
    ~SceneRenderer();

    SceneRenderer(SceneRenderer const &) = delete;
    SceneRenderer &operator=(SceneRenderer const &) = delete;

    void setCamera(RestrictedEntity<Camera3D> camera);
    void preFrame(RestrictedEntity<vk::Image> target, uint frameIndex, float deltatime);
    void render(CommandBuffers &commandBuffers);
};

struct PassData {
    Registry *registry = nullptr;
    vk::RingBuffer *uniformBuffer;
    DescriptorManager *descManager;

    vk::Device *device;
    VkFormat depthFormat = VK_FORMAT_UNDEFINED;
    Entity camera;
    uint frameIndex = 0;
    float deltatime;

    // Images if they were updated, INVALID_ENTITY otherwise.
    Entity images; // ProcessedImages
};

};
