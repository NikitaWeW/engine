#pragma once
#include "engine/core/RenderGraph.hpp"
#include "engine/scene/UI.hpp"

namespace egn {

void addUiRenderPass(rg::RenderGraphBuilder &builder, std::string const &dst, std::string const &name = "ui_renderer");

}
