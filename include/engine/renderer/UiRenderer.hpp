#pragma once
#include "engine/renderer/IRenderer.hpp"
#include "engine/scene/UI.hpp"

namespace egn {

class UiRenderer : public IRenderer {
private:
    Entity mTarget;
    Entity mRoot;
public:
    void setRoot(Entity e);
    void preFrame(RestrictedEntity<vk::Image> target, uint frameIndex) override;
    void render(CommandBuffers &commandBuffers) override;
};

}