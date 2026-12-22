#pragma once
#include "engine/renderer/IRenderer.hpp"
#include "engine/scene/UI.hpp"

namespace egn {

class UiRenderer : public IRenderer {
private:
    Entity mTarget;
    Entity mRoot;
    float mDeltatime = 0;
    struct UiRendererRenderData *mRenderData = nullptr;
public:
    UiRenderer(egn::vk::Device const &device);
    ~UiRenderer();
    void setRoot(Entity e);
    void preFrame(RestrictedEntity<vk::Image> target, uint frameIndex, float deltatime) override;
    void render(CommandBuffers &commandBuffers) override;
};

}