#pragma once
#include "engine/core/RenderGraph.hpp"
#include "engine/scene/UI.hpp"

namespace egn {

// Component
// The root ui element
struct UiTarget { };

void addUiPass(rg::RenderGraphBuilder &builder, std::string const &dst, std::string const &name = "ui");

}
