// No gen ai.
// Every line written by hand.

#include "engine/core/RenderGraph.hpp"
#include "tracy/Tracy.hpp"

#ifndef RENDER_GRAPH_LOG
#define RENDER_GRAPH_LOG 1
#endif

#if RENDER_GRAPH_LOG
#define RG_LOG_TRACE LOG_TRACE
#else
#define RG_LOG_TRACE(...)
#endif

using namespace egn;
using namespace egn::rg;

enum class NodeState { None = 0, Visited, Added };

RenderGraphResourceCreateInfo::RenderGraphResourceCreateInfo() {
}
RenderGraphResourceCreateInfo::RenderGraphResourceCreateInfo(RenderGraphResourceCreateInfo const &o) {
    *this = o;
}
RenderGraphResourceCreateInfo::RenderGraphResourceCreateInfo(RenderGraphResourceCreateInfo &&o) {
    *this = std::move(o);
}
RenderGraphResourceCreateInfo &RenderGraphResourceCreateInfo::operator=(RenderGraphResourceCreateInfo const &o) {
    type = o.type;
    switch(type) {
        case External: external = o.external; break;
        case Image: image = o.image; break;
        case Buffer: buffer = o.buffer; break;
        case None: break;
    }
    return *this;
}
RenderGraphResourceCreateInfo &RenderGraphResourceCreateInfo::operator=(RenderGraphResourceCreateInfo &&o) {
    type = std::move(o.type);
    switch(type) {
        case External: external = std::move(o.external); break;
        case Image: image = std::move(o.image); break;
        case Buffer: buffer = std::move(o.buffer); break;
        case None: break;
    }
    return *this;
}
RenderGraphResourceCreateInfo::~RenderGraphResourceCreateInfo() {
}
RenderGraphResourceCreateInfo::RenderGraphResourceCreateInfo(RenderGraphExternalResourceInfo const &info) {
    type = External;
    external = info;
}
RenderGraphResourceCreateInfo::RenderGraphResourceCreateInfo(RenderGraphImageCreateInfo const &info) {
    type = Image;
    image = info;
}
RenderGraphResourceCreateInfo::RenderGraphResourceCreateInfo(RenderGraphBufferCreateInfo const &info) {
    type = Buffer;
    buffer = info;
}

struct ResourceAllocationInfo {
    RenderGraphResourceCreateInfo ci;
    VkImageUsageFlags imageUsage = 0;
    VkBufferUsageFlags bufferUsage = 0;
    VkDeviceSize bufferSize = 0;
};
struct PlzAllocate { };
struct egn::rg::_impl::RenderGraphImpl {
    vk::AllocationCreateInfo allocInfo;
    Registry *reg = nullptr;
    vk::QueueFamilies queueFamilies;

    std::unordered_set<uint32_t> resourcePool;
    std::unordered_map<std::string, NodeState> nodeState;
    std::unordered_map<std::string, RenderPass> passes;
    std::unordered_map<std::string, RenderGraphResourceInfo> resources;
    std::unordered_map<std::string, AliasResourceInfo> aliases;
    std::unordered_map<uint32_t, PhysicalResourceInfo> physicalResources;
    std::vector<std::string> passStack;
    uint32_t nextId = 1;

    inline bool isAlias(std::string const &name) const {
        return aliases.contains(name);
    }
    inline RenderGraphResourceInfo &getRes(std::string const &name) {
        if(isAlias(name))
            return resources.at(getAlias(name).realTarget);
        return resources.at(name);
    }
    inline AliasResourceInfo &getAlias(std::string const &name) {
        return aliases.at(name);
    }
    inline Entity &getPhysical(std::string const &name) {
        return physicalResources.at(getRes(name).physicalResourceId).resource;
    }

    inline RenderGraphResourceInfo const &getRes(std::string const &name) const {
        return const_cast<RenderGraphImpl *>(this)->getRes(name);
    }
    inline AliasResourceInfo const &getAlias(std::string const &name) const {
        return const_cast<RenderGraphImpl *>(this)->getAlias(name);
    }
};

bool RenderGraphResourceBuilder::addResource(std::string const &name, RenderGraphResourceCreateInfo info) {
    if(info.type == RenderGraphResourceCreateInfo::None) {
        LOG_ERROR("Invalid resource type ResourceCreateInfo::None!");
        return false;
    }
    if(mResources.contains(std::string(name))) {
        LOG_ERROR("External resource \"{}\" already exists!", name);
        return false;
    }
    mResources[std::string(name)] = info;
    return true;
}
void RenderGraphResourceBuilder::addAliasResource(std::string const &name, std::string const &src) {
    if(mResources.contains(name)) {
        mResources.erase(name);
    }
    mAliasResources[name] = src;
}
bool RenderGraphResourceBuilder::contains(std::string const &name) const {
    return mResources.contains(name) || mAliasResources.contains(name);
}

RenderPassBuilder::RenderPassBuilder(RenderGraphResourceBuilder *resourceBuilder) {
    mResourceBuilder = resourceBuilder;
}
RenderGraphResourceBuilder *RenderPassBuilder::resource() {
    return mResourceBuilder;
}
void RenderPassBuilder::addResourceRead(ResourceReadUsage const &resource) {
    mReads.emplace_back(resource);
}
void RenderPassBuilder::addResourceWrite(ResourceUsage const &resource) {
    mWrites.emplace_back(resource);
}
void RenderPassBuilder::addExplicitDependency(std::string_view passName) {
    mExplicitDependencies.emplace_back(passName);
}

std::vector<ResourceReadUsage> const &RenderPassBuilder::getReads() const {
    return mReads;
}
std::vector<ResourceUsage> const &RenderPassBuilder::getWrites() const {
    return mWrites;
}
std::vector<std::string> const &RenderPassBuilder::getExplicitDependencies() const {
    return mExplicitDependencies;
}

void RenderGraphBuilder::setAllocInfo(vk::AllocationCreateInfo const &allocInfo, Registry &reg) {
    this->allocInfo = allocInfo;
    this->reg = &reg;
}
void RenderGraphBuilder::setQueueFamilies(vk::QueueFamilies const &queueFamilies) {
    this->queueFamilies = queueFamilies;
}
bool RenderGraphBuilder::addPass(Pass &&pass) {
    if(passes.contains(pass.name)) {
        LOG_ERROR("Pass \"{}\" already exists!", pass.name);
        return false;
    }

    passOrder.emplace_back(pass.name);
    passes[pass.name] = std::move(pass);
    return true;
}
bool RenderGraphBuilder::removePass(std::string const &name) {
    if(!passes.contains(std::string(name))) {
        LOG_ERROR("Cannot remove pass \"{}\": does not exist!", name);
        return false;
    }

    passOrder.erase(std::find(passOrder.begin(), passOrder.end(), name));
    passes.erase(std::string(name));
    return true;
}

RenderGraph::RenderGraph(_impl::RenderGraphImpl *data) {
    mImpl = data;
}
RenderGraph::~RenderGraph() {
    if(mImpl)
        delete mImpl;
}
RenderGraph::RenderGraph(RenderGraph &&rhs) {
    *this = std::move(rhs);
}
RenderGraph &RenderGraph::operator=(RenderGraph &&rhs) {
    std::swap(mImpl, rhs.mImpl);
    return *this;
}
bool RenderGraph::valid() const {
    return mImpl;
}
bool RenderGraph::setResource(std::string const &name, Entity eResource) {
    if(!valid()) {
        return false;
    }
    if(!mImpl->resources.contains(name) && !mImpl->aliases.contains(name)) {
        LOG_ERROR("Resource \"{}\" is neither a render graph resource nor alias!", name);
        return false;
    }

    auto &res = mImpl->getRes(name);
    auto &physical = mImpl->physicalResources.at(res.physicalResourceId);
    if(physical.used.size() == 1) {
        physical.resource = eResource;
    } else {
        assert(physical.used.size() > 1);
        physical.used.erase(std::remove(physical.used.begin(), physical.used.end(), res.name), physical.used.end());
        auto it = std::find_if(mImpl->physicalResources.begin(), mImpl->physicalResources.end(), [&](auto const &e) {
            return e.second.resource == eResource;
        });
        auto id = it == mImpl->physicalResources.end() ? mImpl->nextId++ : it->second.index;
        auto &newPhysical = mImpl->physicalResources[id];
        newPhysical.index = id;
        newPhysical.resource = eResource;
        newPhysical.used.emplace_back(res.name);
        res.physicalResourceId = newPhysical.index;
    }

    return true;
}
bool RenderGraph::setResource(uint32_t const &id, Entity eResource) {
    if(!valid()) {
        return false;
    }
    if(!mImpl->physicalResources.contains(id)) {
        LOG_ERROR("Resource {} is not a physical resource!", id);
        return false;
    }

    auto &res = mImpl->physicalResources.at(id);
    res.resource = eResource;

    return true;
}

std::unordered_map<std::string, RenderGraphResourceInfo> const &RenderGraph::getResources() const {
    return mImpl->resources;
}
std::unordered_map<std::string, AliasResourceInfo> const &RenderGraph::getAliasResources() const {
    return mImpl->aliases;
}
std::unordered_map<uint32_t, PhysicalResourceInfo> const &RenderGraph::getPhysicalResources() const {
    return mImpl->physicalResources;
}

RenderPass const *RenderGraph::getPass(std::string const &name) const {
    assert(valid());

    if(!mImpl->passes.contains(std::string(name))) {
        LOG_ERROR("Render graph does not contain pass \"{}\"", name);
        return nullptr;
    }

    return &mImpl->passes.at(std::string(name));
}
std::vector<std::string> const &RenderGraph::getPassStack() const {
    assert(valid());

    return mImpl->passStack;
}

static std::string collapseAttributes(std::vector<std::string> const &attributes) {
    std::string res;
    for(auto const &attrib : attributes)
        res.append("[").append(attrib).append("]");
    return res;
}
std::string egn::rg::dumpGraphviz(RenderGraph const &graph, int indent, GraphvizSettings settings) {
    ZoneScoped;

    assert(graph.valid());

    std::stringstream ss;
    auto newline = [indent](int i) { return (indent >= 0) ? ("\n" + std::string(i, ' ')) : " "; };

    ss << "digraph RenderGraph {";
    for(auto const &attrib : settings.graphAttributes)
        ss << newline(indent) << attrib << ";";

    std::string nodeAttributes = collapseAttributes(settings.nodeAttributes);
    std::string edgeAttributes = collapseAttributes(settings.edgeAttributes);

    for(auto passName : graph.getPassStack()) {
        auto pass = graph.getPass(passName);
        passName.erase(std::remove(passName.begin(), passName.end(), '\"'), passName.end());

        ss << newline(indent) << "\"" << passName << "\" " << nodeAttributes << ";";

        for(auto info : pass->reads) {
            info.name.erase(std::remove(info.name.begin(), info.name.end(), '\"'), info.name.end());
            if(graph.getAliasResources().contains(info.name)) {
                info.name = graph.getAliasResources().at(info.name).realTarget;
            }
            auto const &resource = graph.getResources().at(info.name);
            ss << newline(indent)
               << fmt::format("\"{}\" -> \"{}\" [label=\"{}\"]{}",
                      resource.usage.used.at(resource.usage.written.index).name,
                      passName,
                      info.name,
                      edgeAttributes);
        }
    }

    ss << newline(0) << "}";

    return ss.str();
}

bool egn::rg::_impl::setupRenderGraph(RenderGraphBuilder const &builder, void *data, RenderGraphImpl &renderGraph) {
    ZoneScoped;

    if(builder.allocInfo.has_value()) {
        renderGraph.reg = builder.reg;
        renderGraph.allocInfo = builder.allocInfo.value();
    }
    assert(builder.queueFamilies.has_value() && "Forgot to call RenderGraphBuilder::setQueueFamilies?");
    renderGraph.queueFamilies = builder.queueFamilies.value();

    RenderGraphResourceBuilder resourceBuilder = builder.mResources;
    struct ExplicitDependency {
        std::string dependent;
        std::string dependency;
    };
    std::vector<ExplicitDependency> dependencies;

    for(auto const &passName : builder.passOrder) {
        auto &pass = builder.passes.at(passName);
        if(renderGraph.passes.contains(passName)) {
            LOG_ERROR("Render graph already contains pass \"{}\"", passName);
            return false;
        }

        auto &renderGraphPass = renderGraph.passes[passName] = RenderPass{
            .name = pass.name,
            .queue = pass.queue,
            .storage = std::unique_ptr<IRenderPassStorage>(pass.storage->clone()),
        };

        RG_LOG_TRACE("Adding pass {} queue {}", renderGraphPass.name, string_VkQueueFlagBits(renderGraphPass.queue));

        RenderPassBuilder passBuilder(&resourceBuilder);
        renderGraphPass.storage->setup(passBuilder, data);
        for(auto const &[name, traits] : passBuilder.getWrites()) {
            RG_LOG_TRACE("  Writes {} {}", name, string_VkAccessFlags2(traits.access));
            auto &resourceInfo = renderGraph.resources[name];

            if(resourceInfo.usage.written.index != -1) {
                LOG_ERROR("Cannot write to resource \"{}\" more than once!(error in pass \"{}\")", name, renderGraphPass.name);
                return false;
            }
            resourceInfo.name = name;
            resourceInfo.usage.written.index = resourceInfo.usage.used.size();
            resourceInfo.usage.used.emplace_back(renderGraphPass.name, traits);

            renderGraphPass.writes.emplace_back(name, traits);
        }
        for(auto const &info : passBuilder.getReads()) {
            RG_LOG_TRACE("  Reads {} {}", info.name, string_VkAccessFlags2(info.traits.access));
            auto &resourceInfo = renderGraph.resources[info.name];
            if(resourceInfo.usage.written.index != -1 && resourceInfo.usage.used.at(resourceInfo.usage.written.index).name == renderGraphPass.name) {
                LOG_ERROR("Cannot read and write to the same resource \"{}\". Use different names! (error in pass \"{}\")",
                    info.name,
                    renderGraphPass.name);
                return false;
            }

            resourceInfo.name = info.name;
            resourceInfo.usage.read.emplace_back(resourceInfo.usage.used.size(), info.history);
            resourceInfo.usage.used.emplace_back(renderGraphPass.name, info.traits);

            renderGraphPass.reads.emplace_back(info.name, info.traits);
        }
        for(auto const &dependencyName : passBuilder.getExplicitDependencies()) {
            RG_LOG_TRACE("  Explicitly depends on \"{}\"", dependencyName);
            renderGraphPass.explicitPassDependencies.emplace_back(dependencyName);
            renderGraph.passes[dependencyName].explicitPassDependents.emplace_back(renderGraphPass.name);
            dependencies.emplace_back(passName, dependencyName);
        }
    }

    RG_LOG_TRACE("Resources:");

    for(auto const &[name, info] : resourceBuilder.getResources()) {
#if RENDER_GRAPH_LOG
        if(info.type == RenderGraphResourceCreateInfo::External) {
            RG_LOG_TRACE("  External resource {} {}", name, info.external.eResource);
        } else if(info.type == RenderGraphResourceCreateInfo::Image) {
            RG_LOG_TRACE("  Image resource {} {} {} {}x{}x{} resize to target {} -> {}x{}",
                name,
                string_VkFormat(info.image.imageInfo.format),
                string_VkImageType(info.image.imageInfo.imageType),
                info.image.imageInfo.dimensions.width,
                info.image.imageInfo.dimensions.height,
                info.image.imageInfo.dimensions.depth,
                info.image.resizeToTarget,
                info.image.resizeRatio.x,
                info.image.resizeRatio.y);
        } else if(info.type == RenderGraphResourceCreateInfo::Buffer) {
            RG_LOG_TRACE("  Buffer resource {} {} bytes", name, info.buffer.size);
        }
#endif

        if(renderGraph.resources.contains(name) && renderGraph.resources.at(name).ci.type != RenderGraphResourceCreateInfo::None) {
            LOG_ERROR("Resoure \"{}\" of different type already exists", name);
            return false;
        }

        auto &resourceInfo = renderGraph.resources[name];
        resourceInfo.name = name;
        resourceInfo.ci = RenderGraphResourceCreateInfo(info);
        if(info.type == RenderGraphResourceCreateInfo::External) {
            resourceInfo.physicalResourceId = renderGraph.nextId++;
            auto &physicalInfo = renderGraph.physicalResources[resourceInfo.physicalResourceId];
            physicalInfo.index = resourceInfo.physicalResourceId;
            physicalInfo.resource = info.external.eResource;
            physicalInfo.used.emplace_back(resourceInfo.name);
        }
    }

    // Convert alias resources to their targets
    for(auto const &[name, target] : resourceBuilder.getAliasResources()) {
        RG_LOG_TRACE("  Alias resource \"{}\" -> \"{}\"", name, target);
        if(renderGraph.resources.contains(name) && renderGraph.resources.at(name).ci.type != RenderGraphResourceCreateInfo::None) {
            LOG_ERROR("Resoure \"{}\" of different type already exists", name);
            return false;
        }

        // The alias is unused.
        if(!renderGraph.resources.contains(name)) {
            continue;
        }

        std::string realTarget = target;
        while(resourceBuilder.getAliasResources().contains(realTarget)) {
            realTarget = resourceBuilder.getAliasResources().at(realTarget);
        }

        if(!renderGraph.resources.contains(realTarget)) {
            LOG_ERROR("Resource \"{}\" aliases non-existing resource \"{}\"!", name, realTarget);
            return false;
        }

        auto const &srcResource = renderGraph.resources.at(name);

        auto &targetResource = renderGraph.resources.at(realTarget);
        targetResource.aliased.emplace_back(name);

        auto &aliasInfo = renderGraph.aliases[name];
        aliasInfo.name = name;
        aliasInfo.target = target;
        aliasInfo.realTarget = realTarget;
        aliasInfo.usage = srcResource.usage;

        renderGraph.resources.erase(name);
    }

    for(auto const &[dependent, dependency] : dependencies) {
        if(!renderGraph.passes.contains(dependency)) {
            LOG_ERROR("Pass \"{}\" explicitly depends on non-existing pass \"{}\"", dependent, dependency);
            return false;
        }
    }
    for(auto const &[_, pass] : renderGraph.passes) {
        for(auto const &[res, _] : pass.writes) {
            if(!(renderGraph.resources.contains(res) && renderGraph.resources.at(res).ci.type != RenderGraphResourceCreateInfo::None) &&
                !renderGraph.aliases.contains(res)) {
                LOG_ERROR("Pass \"{}\" writes to unknown resource \"{}\"", pass.name, res);
                return false;
            }
        }
        for(auto const &info : pass.reads) {
            if(!(renderGraph.resources.contains(info.name) && renderGraph.getRes(info.name).ci.type != RenderGraphResourceCreateInfo::None) &&
                !renderGraph.aliases.contains(info.name)) {
                LOG_ERROR("Pass \"{}\" reads from unknown resource \"{}\"", pass.name, info.name);
                return false;
            }
        }
    }

    return true;
}

// Cull passes results of which are not used anywhere,
// Unless the resource is external
static bool isPassUsed(std::string const &name, _impl::RenderGraphImpl const &renderGraph) {
    auto const &pass = renderGraph.passes.at(name);
    for(auto const &resource : pass.writes) {
        if(renderGraph.isAlias(resource.name)) {
            auto const &info = renderGraph.getAlias(resource.name);
            auto const &targetInfo = renderGraph.getRes(info.realTarget);
            if(targetInfo.ci.type == RenderGraphResourceCreateInfo::External) {
                return true;
            }
            if(!info.usage.read.empty()) {
                for(auto const &read : info.usage.read) {
                    auto const &readInfo = info.usage.used.at(read.index);
                    if(readInfo.name != name && isPassUsed(readInfo.name, renderGraph)) {
                        return true;
                    }
                }
            }
            if(!targetInfo.usage.read.empty()) {
                for(auto const &read : targetInfo.usage.read) {
                    auto const &readInfo = targetInfo.usage.used.at(read.index);
                    if(readInfo.name != name && isPassUsed(readInfo.name, renderGraph)) {
                        return true;
                    }
                }
            }
            for(auto const &alias : targetInfo.aliased) {
                auto const &info = renderGraph.getAlias(alias);
                if(renderGraph.getRes(info.realTarget).ci.type == RenderGraphResourceCreateInfo::External) {
                    return true;
                }
                if(!info.usage.read.empty()) {
                    for(auto const &read : info.usage.read) {
                        auto const &readInfo = info.usage.used.at(read.index);
                        if(readInfo.name != name && isPassUsed(readInfo.name, renderGraph)) {
                            return true;
                        }
                    }
                }
            }
        } else {
            auto const &info = renderGraph.getRes(resource.name);
            if(info.ci.type == RenderGraphResourceCreateInfo::External) {
                return true;
            }
            if(!info.usage.read.empty()) {
                for(auto const &read : info.usage.read) {
                    auto const &readInfo = info.usage.used.at(read.index);
                    if(readInfo.name != name && isPassUsed(readInfo.name, renderGraph)) {
                        return true;
                    }
                }
            }
            for(auto const &alias : info.aliased) {
                auto const &info = renderGraph.getAlias(alias);
                if(renderGraph.getRes(info.realTarget).ci.type == RenderGraphResourceCreateInfo::External) {
                    return true;
                }
                if(!info.usage.read.empty()) {
                    for(auto const &read : info.usage.read) {
                        auto const &readInfo = info.usage.used.at(read.index);
                        if(readInfo.name != name && isPassUsed(readInfo.name, renderGraph)) {
                            return true;
                        }
                    }
                }
            }
        }
    }

    RG_LOG_TRACE("Pass \"{}\" is unused!", pass.name);
    return false;
}

// Traverse the DAG
// Bunch of noodles because the render graph is stored in a complex manner, bummer!
static bool processPass(std::string const &passName, _impl::RenderGraphImpl &renderGraph, uint depth, bool backtrack = false) {
    ZoneScoped;

    assert(!passName.empty());

    if(depth == 0) {
        LOG_ERROR("Max depth exceeded!");
        return false;
    }

    auto &nodeState = renderGraph.nodeState[passName];
    if(nodeState == NodeState::Added) {
        return true;
    }

    auto &pass = renderGraph.passes.at(passName);

    if(!isPassUsed(pass.name, renderGraph)) {
        return true;
    }

    RG_LOG_TRACE("Processing pass \"{}\"", pass.name);
    
    // Already checked the dependencies
    // if(nodeState == NodeState::Visited) {
    //     goto check_children;
    // }

    // Process passes that read from history resources
    for(auto const &write : pass.writes) {
        auto const &resource = renderGraph.getRes(write.name);
        for(auto const &dependent : resource.usage.read) {
            if(dependent.history) {
                auto const &name = resource.usage.used.at(dependent.index).name;
                if(name != pass.name) {
                    RG_LOG_TRACE("  \"{}\" reads history \"{}\"", name, resource.name);
                    processPass(name, renderGraph, depth, true);
                }
            }
        }
        for(auto const &aliasName : resource.aliased) {
            auto const &alias = renderGraph.getAlias(aliasName);
            for(auto const &dependent : alias.usage.read) {
                if(dependent.history) {
                    auto const &name = resource.usage.used.at(dependent.index).name;
                    if(name != pass.name) {
                        RG_LOG_TRACE("  \"{}\" reads history \"{}\"", name, resource.name);
                        processPass(name, renderGraph, depth, true);
                    }
                }
            }
        }
    }

    // Process dependencies
    for(auto const &resource : pass.reads) {
        RG_LOG_TRACE("  \"{}\" reads \"{}\" {} history {}",
            pass.name,
            resource.name,
            string_VkAccessFlags2(resource.traits.access),
            resource.history);
        if(renderGraph.isAlias(resource.name)) {
            auto const &info = renderGraph.getAlias(resource.name);
            if(info.usage.written.index == -1) {
                auto const &realResource = renderGraph.getRes(info.realTarget);
                auto const &realDependency = realResource.usage.written.index;
                if(realDependency == -1) {
                    RG_LOG_TRACE("  \"{}\" reads \"{}\" {} history {}, but neither alias \"{}\" nor aliased resource is written!",
                        pass.name,
                        resource.name,
                        string_VkAccessFlags2(resource.traits.access),
                        resource.history,
                        info.realTarget);
                }
                if(!processPass(realResource.usage.used.at(realDependency).name, renderGraph, depth - 1, true)) {
                    return false;
                }
            } else {
                if(!processPass(info.usage.used.at(info.usage.written.index).name, renderGraph, depth - 1, true)) {
                    return false;
                }
            }
        } else {
            auto const &info = renderGraph.getRes(resource.name);
            assert(info.usage.written.index != -1);
            if(!processPass(info.usage.used.at(info.usage.written.index).name, renderGraph, depth - 1, true)) {
                return false;
            }
        }
    }
    for(auto const &dependency : pass.explicitPassDependencies) {
        RG_LOG_TRACE("  \"{}\" depends on \"{}\"", pass.name, dependency);
        if(!processPass(dependency, renderGraph, depth - 1, true)) {
            return false;
        }
    }
    // Process passes that write to the resources that the resources that this pass writes alias
    for(auto const &resource : pass.writes) {
        if(!renderGraph.isAlias(resource.name)) {
            continue;
        }

        auto const &aliasInfo = renderGraph.getAlias(resource.name);
        auto const &usage = renderGraph.isAlias(aliasInfo.target) ? renderGraph.aliases.at(aliasInfo.target).usage : renderGraph.resources.at(aliasInfo.target).usage;

        if(usage.written.index != -1) {
            auto const &dependency = usage.used.at(usage.written.index);
            if(dependency.name != pass.name) {
                RG_LOG_TRACE("  \"{}\" writes to \"{}\" that \"{}\" aliases, which is written.", dependency.name, aliasInfo.target, aliasInfo.name);
                if(!processPass(dependency.name, renderGraph, depth - 1, true)) {
                    return false;
                }
            }
        }
    }

    if(nodeState == NodeState::None) {
        RG_LOG_TRACE("  Adding pass \"{}\"", passName);
        pass.index = renderGraph.passStack.size();
        renderGraph.passStack.emplace_back(pass.name);
        nodeState = NodeState::Added;
        if(backtrack) {
            RG_LOG_TRACE("  Backtracking.");
            return true;
        } 
    }

    // Process dependents
    for(auto const &resource : pass.writes) {
        RG_LOG_TRACE("  \"{}\" writes \"{}\" {}", pass.name, resource.name, string_VkAccessFlags2(resource.traits.access));

        if(renderGraph.isAlias(resource.name)) {
            auto const &info = renderGraph.getAlias(resource.name);
            for(auto const &dependency : info.usage.read)
                if(!processPass(info.usage.used.at(dependency.index).name, renderGraph, depth - 1, backtrack))
                    return false;

            // Process passes that read from the actual resource
            // If there is no pass that writes directly to it
            auto const &target = renderGraph.getRes(info.realTarget);
            for(auto const &dependency : target.usage.read)
                if(!processPass(target.usage.used.at(dependency.index).name, renderGraph, depth - 1, backtrack))
                    return false;

            for(auto const &alias : target.aliased) {
                auto const &aliasInfo = renderGraph.getAlias(alias);
                if(aliasInfo.target != resource.name) {
                    continue;
                }

                for(auto const &dependent : aliasInfo.usage.read) {
                    if(!processPass(aliasInfo.usage.used.at(dependent.index).name, renderGraph, depth - 1, backtrack))
                        return false;
                }
            }
        } else {
            auto const &info = renderGraph.getRes(resource.name);
            for(auto const &dependent : info.usage.read) {
                if(!processPass(info.usage.used.at(dependent.index).name, renderGraph, depth - 1, backtrack))
                    return false;
            }
            for(auto const &alias : info.aliased) {
                auto const &aliasInfo = renderGraph.getAlias(alias);
                if(aliasInfo.target != resource.name) {
                    continue;
                }

                for(auto const &dependent : aliasInfo.usage.read) {
                    if(!processPass(aliasInfo.usage.used.at(dependent.index).name, renderGraph, depth - 1, backtrack))
                        return false;
                }
            }
        }
    }
    for(auto const &passName : pass.explicitPassDependents) {
        if(!processPass(passName, renderGraph, depth - 1, backtrack)) {
            return false;
        }
    }

    return true;
}
static void calculateLifetimes(_impl::RenderGraphImpl &renderGraph) {
    ZoneScoped;

    for(auto &[_, resource] : renderGraph.resources) {
        for(auto const &dependency : resource.usage.read) {
            auto const &pass = renderGraph.passes.at(resource.usage.used.at(dependency.index).name);
            resource.usage.lifetimeEnd = std::max(resource.usage.lifetimeEnd, pass.index);
        }
        if(resource.usage.written.index != -1) {
            auto const &pass = renderGraph.passes.at(resource.usage.used.at(resource.usage.written.index).name);
            resource.usage.lifetimeBegin = std::min(resource.usage.lifetimeBegin, pass.index);
        }
        for(auto const &alias : resource.aliased) {
            auto const &info = renderGraph.getAlias(alias);
            for(auto const &dependency : info.usage.read) {
                auto const &pass = renderGraph.passes.at(info.usage.used.at(dependency.index).name);
                resource.usage.lifetimeEnd = std::max(resource.usage.lifetimeEnd, pass.index);
            }
            if(info.usage.written.index != -1) {
                auto const &pass = renderGraph.passes.at(resource.usage.used.at(resource.usage.written.index).name);
                resource.usage.lifetimeBegin = std::min(resource.usage.lifetimeBegin, pass.index);
            }
        }
    }
}
static bool isCompatible(RenderGraphImageCreateInfo const &first, RenderGraphImageCreateInfo const &second) {
    // clang-format off
    return // oh god here we go again
        first.resizeToTarget == second.resizeToTarget && (!first.resizeToTarget || vecEquals(first.resizeRatio, second.resizeRatio)) &&
        first.imageInfo.imageType == second.imageInfo.imageType && first.imageInfo.format == second.imageInfo.format &&
        (first.resizeToTarget || (first.imageInfo.dimensions.width == second.imageInfo.dimensions.width &&
                                     first.imageInfo.dimensions.height == second.imageInfo.dimensions.height &&
                                     first.imageInfo.dimensions.depth == second.imageInfo.dimensions.depth &&
                                     first.imageInfo.dimensions.mipLevels == second.imageInfo.dimensions.mipLevels &&
                                     first.imageInfo.dimensions.arrayLayers == second.imageInfo.dimensions.arrayLayers &&
                                     first.imageInfo.dimensions.samples == second.imageInfo.dimensions.samples)) &&
        (first.imageInfo.sampler.flags & second.imageInfo.sampler.flags) && first.imageInfo.sampler.magFilter == second.imageInfo.sampler.magFilter &&
        first.imageInfo.sampler.minFilter == second.imageInfo.sampler.minFilter &&
        first.imageInfo.sampler.mipmapMode == second.imageInfo.sampler.mipmapMode && // still... going...
        first.imageInfo.sampler.addressModeU == second.imageInfo.sampler.addressModeU &&
        first.imageInfo.sampler.addressModeV == second.imageInfo.sampler.addressModeV &&
        first.imageInfo.sampler.addressModeW == second.imageInfo.sampler.addressModeW &&
        std::abs(first.imageInfo.sampler.mipLodBias - second.imageInfo.sampler.mipLodBias) <= 1e-6 &&
        first.imageInfo.sampler.anisotropyEnable == second.imageInfo.sampler.anisotropyEnable &&
        std::abs(first.imageInfo.sampler.maxAnisotropy - second.imageInfo.sampler.maxAnisotropy) <= 1e-6 &&
        first.imageInfo.sampler.compareEnable == second.imageInfo.sampler.compareEnable &&
        first.imageInfo.sampler.compareOp == second.imageInfo.sampler.compareOp &&
        std::abs(first.imageInfo.sampler.minLod - second.imageInfo.sampler.minLod) <= 1e-6 &&
        first.imageInfo.sampler.borderColor == second.imageInfo.sampler.borderColor &&
        std::abs(first.imageInfo.sampler.customBorderColor.r - second.imageInfo.sampler.customBorderColor.r) <= 1e-6 &&
        std::abs(first.imageInfo.sampler.customBorderColor.g - second.imageInfo.sampler.customBorderColor.g) <= 1e-6 &&
        std::abs(first.imageInfo.sampler.customBorderColor.b - second.imageInfo.sampler.customBorderColor.b) <= 1e-6 &&
        std::abs(first.imageInfo.sampler.customBorderColor.a - second.imageInfo.sampler.customBorderColor.a) <= 1e-6 &&
        first.imageInfo.sampler.unnormalizedCoordinates == second.imageInfo.sampler.unnormalizedCoordinates;
    // clang-format on
} // let's never do THAT again...
// Additionally checks the type of an external resource
static RenderGraphResourceCreateInfo::Type getResourceType(RestrictedEntity<ResourceAllocationInfo> e) {
    ZoneScoped;

    auto const &info = *e;
    if(info.ci.type == RenderGraphResourceCreateInfo::External) {
        assert(e.contains<vk::Image>() || e.contains<vk::Buffer>());
        return e.contains<vk::Image>() ? RenderGraphResourceCreateInfo::Image : RenderGraphResourceCreateInfo::Buffer;
    } else {
        return info.ci.type;
    }
}
static bool isResourceCompatible(Entity e, RenderGraphResourceCreateInfo const &ci, VkImageUsageFlags usage) {
    assert(e);
    assert(e.contains<RenderGraphResourceCreateInfo>());
    auto type = getResourceType(e);

    if(type != ci.type)
        return false;

    // External resources must mach the usage
    if(e.contains<vk::Image>() && (e.get<vk::Image>().createInfo.usage & usage) != usage) {
        return false;
    }

    auto const &poolCi = e.get<RenderGraphResourceCreateInfo>();

    if(ci.type == RenderGraphResourceCreateInfo::Image && !isCompatible(ci.image, poolCi.image)) {
        return false;
    }

    return true;
}
static uint32_t findPoolResource(RenderGraphResourceCreateInfo const &ci, _impl::RenderGraphImpl &renderGraph, VkImageUsageFlags usage = 0) {
    ZoneScoped;

    for(auto poolRes : renderGraph.resourcePool) {
        auto const &physical = renderGraph.physicalResources.at(poolRes);
        if(isResourceCompatible(physical.resource, ci, usage)) {
            renderGraph.resourcePool.erase(poolRes);
            return poolRes;
        }
    }
    if(renderGraph.reg) {
        for(auto freeRes : renderGraph.reg->view<RenderGraphUnusedResource>()) {
            if(isResourceCompatible(freeRes, ci, usage)) {
                freeRes.erase<RenderGraphUnusedResource>();
                // emplace new physical resource entry
                auto id = renderGraph.nextId++;
                auto &newRes = renderGraph.physicalResources[id];
                newRes.index = id;
                newRes.resource = freeRes;
                return id;
            }
        }
    }

    return 0;
}
static void aliasResources(_impl::RenderGraphImpl &renderGraph) {
    ZoneScoped;

    RG_LOG_TRACE("Aliasing resources");
    for(uint i = 0; i < renderGraph.passStack.size(); ++i) {
        auto const &pass = renderGraph.passes.at(renderGraph.passStack.at(i));

        RG_LOG_TRACE("  Processing pass {}", pass.name);

        // Allocate
        for(auto const &[resourceName, traits] : pass.writes) {
            auto &resource = renderGraph.getRes(resourceName);

            // External resources are not used before their lifetimes
            // It's a feature now!
            if(resource.ci.type == RenderGraphResourceCreateInfo::External)
                continue;

            // Already allocated.
            if(resource.physicalResourceId == 0) {
                resource.physicalResourceId = findPoolResource(resource.ci, renderGraph);

                if(resource.physicalResourceId == 0) {
                    assert(renderGraph.reg && "Should have called RenderGraphBuilder::setAllocInfo!");
                    resource.physicalResourceId = renderGraph.nextId++;
                    auto &physicalResource = renderGraph.physicalResources[resource.physicalResourceId];
                    physicalResource.index = resource.physicalResourceId;
                    physicalResource.resource = renderGraph.reg->create(resource.ci);
                    physicalResource.resource.name(resourceName);
                    RG_LOG_TRACE("    Adding new pool resource {} -> {} for {} {}",
                        physicalResource.index,
                        physicalResource.resource,
                        resourceName,
                        string_VkAccessFlagBits2(traits.access));
                } else {
                    auto &physicalResource = renderGraph.physicalResources.at(resource.physicalResourceId);
                    physicalResource.resource.name(std::string(physicalResource.resource.name()) + "," + resourceName);
                    RG_LOG_TRACE("    Found pool resource {} -> {} for resource {} {}",
                        physicalResource.index,
                        physicalResource.resource,
                        resourceName,
                        string_VkAccessFlagBits2(traits.access));
                }
            }
            auto &physicalResource = renderGraph.physicalResources.at(resource.physicalResourceId);
            physicalResource.used.emplace_back(resource.name);

            physicalResource.resource.try_emplace<PlzAllocate>();
            auto &allocInfo = physicalResource.resource.try_emplace<ResourceAllocationInfo>(ResourceAllocationInfo{ .ci = resource.ci });
            allocInfo.imageUsage |= traits.imageTraits.usage;
            allocInfo.bufferUsage |= traits.bufferTraits.usage;
            allocInfo.bufferSize = std::max<VkDeviceSize>(allocInfo.bufferSize, traits.bufferTraits.size + traits.bufferTraits.offset);
        }

        // Free
        for(auto const &info : pass.reads) {
            auto &resource = renderGraph.getRes(info.name);
            // Placeholder resources may not be recycled
            if(resource.physicalResourceId == 0)
                continue;
            auto const &ci = resource.ci;
            auto &physicalResource = renderGraph.physicalResources.at(resource.physicalResourceId);

            if(physicalResource.resource.contains<ResourceAllocationInfo>()) {
                auto &allocInfo = physicalResource.resource.get<ResourceAllocationInfo>();
                if(ci.type == RenderGraphResourceCreateInfo::Image) {
                    allocInfo.imageUsage |= info.traits.imageTraits.usage;
                } else {
                    allocInfo.bufferUsage |= info.traits.bufferTraits.usage;
                }
            }

            // May not use resources if the contents are used in the next frame
            if(info.history)
                continue;

            if(resource.usage.lifetimeEnd <= i) {
                RG_LOG_TRACE("    Freeing resource {} {}", resource.name, physicalResource.resource);
                renderGraph.resourcePool.emplace(physicalResource.resource);
            }
        }
    }
}
// Sorts the resource usage chronologically
static void sortResourceUsage(_impl::RenderGraphImpl &renderGraph) {
    ZoneScoped;
    std::unordered_map<uint32_t, uint32_t> resourceUsage;

    for(auto const &passName : renderGraph.passStack) {
        auto const &pass = renderGraph.passes.at(passName);
        for(auto const &usage : pass.reads) {
            auto const &res = renderGraph.getRes(usage.name);
            auto &physical = renderGraph.physicalResources.at(res.physicalResourceId);
            auto it = std::find_if(physical.used.begin(), physical.used.end(), [&](auto const &e) { return e == res.name; });
            assert(it != physical.used.end());
            auto &used = resourceUsage[physical.index];
            // Check against sorting the same resource but aliased more than once.
            if(std::distance(physical.used.begin(), it) >= used) {
                std::swap(physical.used[used], *it);
                ++used;
            }
        }
    }

    for(auto [_, res] : renderGraph.resources) {
        auto oldUsage = res.usage.used;
        std::sort(res.usage.used.begin(), res.usage.used.end(), [&](auto const &lhs, auto const &rhs) {
            return renderGraph.passes.at(lhs.name).index < renderGraph.passes.at(rhs.name).index;
        });
        for(uint32_t i = 0; i < res.usage.read.size(); ++i) {
            auto &index = res.usage.read[i].index;
            auto const &oldName = oldUsage[index].name;
            index = std::distance(std::find_if(res.usage.used.begin(), res.usage.used.end(), [&](auto const &e) { return e.name == oldName; }),
                res.usage.used.begin());
        }
        auto const &oldName = oldUsage[res.usage.written.index].name;
        res.usage.written.index = std::distance(std::find_if(res.usage.used.begin(),
                                                    res.usage.used.end(),
                                                    [&](auto const &e) { return e.name == oldName; }),
            res.usage.used.begin());
    }
}
static void allocateResources(_impl::RenderGraphImpl &renderGraph) {
    ZoneScoped;

    RG_LOG_TRACE("Allocating resources");
    if(!renderGraph.reg)
        return;
    for(auto e : renderGraph.reg->view<ResourceAllocationInfo, PlzAllocate>()) {
        auto const &allocInfo = e.get<ResourceAllocationInfo>();
        e.emplace<RenderGraphResource>();
        e.try_erase<RenderGraphUnusedResource>();
        e.erase<PlzAllocate>();

        assert(allocInfo.ci.type == RenderGraphResourceCreateInfo::Image || allocInfo.ci.type == RenderGraphResourceCreateInfo::Buffer);

        if(allocInfo.ci.type == RenderGraphResourceCreateInfo::Image) {
            RG_LOG_TRACE("  Allocating image resource {} for {}", static_cast<Entity &>(e), string_VkImageUsageFlags(allocInfo.imageUsage));
            assert(allocInfo.imageUsage != 0);
            vk::ImageCreateInfo imageCreateInfo{
                .usage = allocInfo.imageUsage,
                .allocInfo = renderGraph.allocInfo,
                .image = allocInfo.ci.image.imageInfo,
            };
            imageCreateInfo.name = e.name();

            if(allocInfo.ci.image.resizeToTarget) {
                e.emplace<ResizeToTarget>(allocInfo.ci.image.resizeRatio);
                e.emplace<vk::ImageCreateInfo>(imageCreateInfo); // Defer the image creation.
            } else {
                e.emplace<vk::Image>(vk::makeImage(imageCreateInfo));
                assert(e.get<vk::Image>().image);
                assert(e.get<vk::Image>().view);
            }
        } else {
            RG_LOG_TRACE("  Allocating buffer resource {} for {} {} bytes",
                static_cast<Entity &>(e),
                string_VkBufferUsageFlags(allocInfo.bufferUsage),
                allocInfo.bufferSize);
            assert(allocInfo.bufferUsage != 0);
            assert(allocInfo.bufferSize != 0);
            vk::BufferCreateInfo bufferCreateInfo{
                .usage = allocInfo.bufferUsage,
                .allocInfo = renderGraph.allocInfo,
                .size = allocInfo.bufferSize,
                .map = false,
            };
            bufferCreateInfo.name = e.name();

            e.emplace<vk::Buffer>(vk::makeBuffer(bufferCreateInfo));
        }
    }
}
static bool isReadOnly(VkAccessFlags2 flags) {
    // clang-format off
    static constexpr VkAccessFlags2 ALL_READ_FLAGS = 
        VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT |
        VK_ACCESS_2_INDEX_READ_BIT |
        VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT |
        VK_ACCESS_2_UNIFORM_READ_BIT |
        VK_ACCESS_2_INPUT_ATTACHMENT_READ_BIT |
        VK_ACCESS_2_SHADER_READ_BIT |
        VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT |
        VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
        VK_ACCESS_2_TRANSFER_READ_BIT |
        VK_ACCESS_2_HOST_READ_BIT |
        VK_ACCESS_2_MEMORY_READ_BIT |
        VK_ACCESS_2_SHADER_SAMPLED_READ_BIT |
        VK_ACCESS_2_SHADER_STORAGE_READ_BIT |
        VK_ACCESS_2_VIDEO_DECODE_READ_BIT_KHR |
        VK_ACCESS_2_SAMPLER_HEAP_READ_BIT_EXT |
        VK_ACCESS_2_RESOURCE_HEAP_READ_BIT_EXT |
        VK_ACCESS_2_VIDEO_ENCODE_READ_BIT_KHR |
        VK_ACCESS_2_SHADER_TILE_ATTACHMENT_READ_BIT_QCOM |
        VK_ACCESS_2_INDIRECT_COMMAND_READ_BIT_KHR |
        VK_ACCESS_2_INDEX_READ_BIT_KHR |
        VK_ACCESS_2_VERTEX_ATTRIBUTE_READ_BIT_KHR |
        VK_ACCESS_2_UNIFORM_READ_BIT_KHR |
        VK_ACCESS_2_INPUT_ATTACHMENT_READ_BIT_KHR |
        VK_ACCESS_2_SHADER_READ_BIT_KHR |
        VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT_KHR |
        VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT_KHR |
        VK_ACCESS_2_TRANSFER_READ_BIT_KHR |
        VK_ACCESS_2_HOST_READ_BIT_KHR |
        VK_ACCESS_2_MEMORY_READ_BIT_KHR |
        VK_ACCESS_2_SHADER_SAMPLED_READ_BIT_KHR |
        VK_ACCESS_2_SHADER_STORAGE_READ_BIT_KHR |
        VK_ACCESS_2_TRANSFORM_FEEDBACK_COUNTER_READ_BIT_EXT |
        VK_ACCESS_2_CONDITIONAL_RENDERING_READ_BIT_EXT |
        VK_ACCESS_2_COMMAND_PREPROCESS_READ_BIT_NV |
        VK_ACCESS_2_COMMAND_PREPROCESS_READ_BIT_EXT |
        VK_ACCESS_2_FRAGMENT_SHADING_RATE_ATTACHMENT_READ_BIT_KHR |
        VK_ACCESS_2_SHADING_RATE_IMAGE_READ_BIT_NV |
        VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR |
        VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_NV |
        VK_ACCESS_2_FRAGMENT_DENSITY_MAP_READ_BIT_EXT |
        VK_ACCESS_2_COLOR_ATTACHMENT_READ_NONCOHERENT_BIT_EXT |
        VK_ACCESS_2_DESCRIPTOR_BUFFER_READ_BIT_EXT |
        VK_ACCESS_2_INVOCATION_MASK_READ_BIT_HUAWEI |
        VK_ACCESS_2_SHADER_BINDING_TABLE_READ_BIT_KHR |
        VK_ACCESS_2_MICROMAP_READ_BIT_EXT |
        VK_ACCESS_2_OPTICAL_FLOW_READ_BIT_NV |
        VK_ACCESS_2_DATA_GRAPH_READ_BIT_ARM |
        VK_ACCESS_2_MEMORY_DECOMPRESSION_READ_BIT_EXT;
    // clang-format on

    return (flags & ALL_READ_FLAGS) == flags;
}
// Splits overlapping resource subranges.
// A totally overcomplicated solution to an impractical problem.
struct ResourceState {
    Barrier::Subrange subrange;
    Barrier::Scope scope;
};
struct ResourceStateTransition {
    Barrier::Subrange subrange;
    Barrier::Scope src;
    Barrier::Scope dst;
};
struct TransitionResult {
    std::vector<ResourceState> newStates; // Newly partitioned states
    std::vector<ResourceState> changedStates; // Src scopes for affected ranges (for barrier placement).
};

static TransitionResult
transition(std::vector<ResourceState> const &old, VkDeviceSize newRangeBegin, VkDeviceSize newRangeEnd, Barrier::Scope const &newScope) {
    TransitionResult result;
    result.newStates.reserve(old.size() * 2);
    for(auto const &state : old) {
        auto begin = state.subrange.bufferOffset;
        auto end = (state.subrange.bufferSize == VK_WHOLE_SIZE) ? UINT64_MAX : (begin + state.subrange.bufferSize);

        // Cull duplicate RaR barriers
        if(state.scope == newScope && isReadOnly(newScope.access) && isReadOnly(state.scope.access)) {
            result.newStates.emplace_back(state);
            continue;
        }

        // Not touched
        if(end <= newRangeBegin || newRangeEnd <= begin) {
            result.newStates.emplace_back(state);
            continue;
        }

        // Split untouched left
        if(begin < newRangeBegin) {
            result.newStates.emplace_back(
                Barrier::Subrange{
                    .bufferOffset = begin,
                    .bufferSize = newRangeBegin - begin,
                },
                state.scope
            );
        }
        // Split untouched right
        if(newRangeEnd < end) {
            result.newStates.emplace_back(
                Barrier::Subrange{
                    .bufferOffset = newRangeEnd,
                    .bufferSize = end - newRangeEnd,
                },
                state.scope
            );
        }

        auto &change = result.changedStates.emplace_back(ResourceState{
            .subrange = {
                .bufferOffset = glm::max(newRangeBegin, begin),
                .bufferSize = glm::min(newRangeEnd, end) - glm::max(newRangeBegin, begin),
            },
            .scope = state.scope
        });

        // Dont flush after read
        if(isReadOnly(state.scope.access)) {
            change.scope.access = VK_ACCESS_2_NONE;
        }
    }

    result.newStates.emplace_back(
        Barrier::Subrange{
            .bufferOffset = newRangeBegin,
            .bufferSize = newRangeEnd - newRangeBegin,
        },
        newScope
    );

    return result;
}

// Splits in this kind of aperture way:
// +--+--+--+--+
// |   2    |  |
// +--+--+--+3 +
// |  |=====|  |
// +1 +--+--+--+
// |  |   4    |
// +--+--+--+--+
static TransitionResult transition(std::vector<ResourceState> const &old, VkImageSubresourceRange const &newRange, Barrier::Scope const &newScope) {
    TransitionResult result;
    result.newStates.reserve(old.size() * 2);

    auto x11 = newRange.baseMipLevel;
    auto y11 = newRange.baseArrayLayer;
    auto x21 = newRange.baseMipLevel + newRange.levelCount;
    auto y21 = newRange.baseArrayLayer + newRange.layerCount;
    for(auto const &state : old) {
        auto x12 = state.subrange.imageSubresourceRange.baseMipLevel;
        auto x22 = state.subrange.imageSubresourceRange.baseMipLevel + state.subrange.imageSubresourceRange.levelCount;
        auto y12 = state.subrange.imageSubresourceRange.baseArrayLayer;
        auto y22 = state.subrange.imageSubresourceRange.baseArrayLayer + state.subrange.imageSubresourceRange.layerCount;

        // Cull duplicate RaR barriers
        if(state.scope == newScope && isReadOnly(newScope.access) && isReadOnly(state.scope.access)) {
            result.newStates.emplace_back(state);
            continue;
        }

        // Not touched
        if((state.subrange.imageSubresourceRange.aspectMask & newRange.aspectMask) == 0 || x22 <= x11 || y21 <= y12 || x21 <= x12 || y22 <= y11) {
            result.newStates.emplace_back(state);
            continue;
        }

        // (1)
        if(x11 < x12) {
            result.newStates.emplace_back(
                Barrier::Subrange{
                    .imageSubresourceRange = {
                        .aspectMask = state.subrange.imageSubresourceRange.aspectMask,
                        .baseMipLevel = x11,
                        .levelCount = x12 - x11,
                        .baseArrayLayer = y11,
                        .layerCount = glm::min(y21, y22) - y11,
                    }
                },
                state.scope
            );
        }
        // (2)
        if(y21 < y22) {
            result.newStates.emplace_back(
                Barrier::Subrange{
                    .imageSubresourceRange = {
                        .aspectMask = state.subrange.imageSubresourceRange.aspectMask,
                        .baseMipLevel = x11,
                        .levelCount = glm::min(x21, x22) - x11,
                        .baseArrayLayer = y21,
                        .layerCount = y22 - y21,
                    }
                },
                state.scope
            );
        }
        // (3)
        if(x21 < x22) {
            result.newStates.emplace_back(
                Barrier::Subrange{
                    .imageSubresourceRange = {
                        .aspectMask = state.subrange.imageSubresourceRange.aspectMask,
                        .baseMipLevel = x21,
                        .levelCount = x22 - x21,
                        .baseArrayLayer = glm::max(y11, y12),
                        .layerCount = y22 - glm::max(y11, y12),
                    }
                },
                state.scope
            );
        }
        // (4)
        if(y11 < y12) {
            result.newStates.emplace_back(
                Barrier::Subrange{
                    .imageSubresourceRange = {
                        .aspectMask = state.subrange.imageSubresourceRange.aspectMask,
                        .baseMipLevel = glm::max(x11, x12),
                        .levelCount = x22 - glm::max(x11, x12),
                        .baseArrayLayer = y11,
                        .layerCount = y12 - y11,
                    }
                },
                state.scope
            );
        }

        // Split center aspect mask
        // Flip bits that are on for both masks
        if(state.subrange.imageSubresourceRange.aspectMask & newRange.aspectMask) {
            auto &aspectMask = result.newStates.emplace_back(Barrier::Subrange{ .imageSubresourceRange = newRange }, newScope)
                                   .subrange.imageSubresourceRange.aspectMask;
            aspectMask = state.subrange.imageSubresourceRange.aspectMask ^ (state.subrange.imageSubresourceRange.aspectMask & newRange.aspectMask);
        }

        auto &change = result.changedStates.emplace_back(ResourceState{
            .subrange = { .imageSubresourceRange{
                .aspectMask = newRange.aspectMask & state.subrange.imageSubresourceRange.aspectMask,
                .baseMipLevel = glm::max(x11, x12),
                .levelCount = glm::min(x21, x22) - glm::max(x11, x12),
                .baseArrayLayer = glm::max(y11, y12),
                .layerCount = glm::min(y21, y22) - glm::max(y11, y12),
            } },
            .scope = state.scope });

        // Dont flush after read
        if(isReadOnly(state.scope.access)) {
            change.scope.access = VK_ACCESS_2_NONE;
        }
    }
    result.newStates.emplace_back(
        Barrier::Subrange{
            .imageSubresourceRange = newRange,
        },
        newScope
    );

    return result;
}
// Use this
static TransitionResult transition(std::vector<ResourceState> const &src, ResourceState const &dst) {
    if(dst.scope.imageUsage) {
        return transition(src, dst.subrange.imageSubresourceRange, dst.scope);
    } else if(dst.scope.bufferUsage) {
        return transition(src, dst.subrange.bufferOffset, dst.subrange.bufferOffset + dst.subrange.bufferSize, dst.scope);
    } else {
        assert(false);
        return { };
    }
}

Barrier::Subrange getFullRange(PhysicalResourceInfo const &resource, _impl::RenderGraphImpl const &renderGraph) {
    if(resource.resource.valid()) {
        if(resource.resource.contains<vk::Image>()) {
            auto const &image = resource.resource.get<vk::Image>().createInfo.image;
            return {
                .imageSubresourceRange = {
                    .aspectMask = image.view.aspectMask,
                    .baseMipLevel = 0,
                    .levelCount = image.dimensions.mipLevels,
                    .baseArrayLayer = 0,
                    .layerCount = image.dimensions.arrayLayers,
                },
            };
        }
        if(resource.resource.contains<vk::ImageCreateInfo>()) {
            auto const &image = resource.resource.get<vk::ImageCreateInfo>().image;
            return {
                .imageSubresourceRange = {
                    .aspectMask = image.view.aspectMask,
                    .baseMipLevel = 0,
                    .levelCount = image.dimensions.mipLevels,
                    .baseArrayLayer = 0,
                    .layerCount = image.dimensions.arrayLayers,
                },
            };
        }
        if(resource.resource.contains<vk::Buffer>()) {
            auto const &buff = resource.resource.get<vk::Buffer>();
            return { .bufferOffset = 0, .bufferSize = buff.createInfo.size };
        }
    }

    // Dummy resource (hes dumb)

    Barrier::Subrange range;
    range.bufferOffset = 0;
    range.imageSubresourceRange.baseMipLevel = 0;
    range.imageSubresourceRange.baseArrayLayer = 0;
    for(auto const &resName : resource.used) {
        auto const &res = renderGraph.resources.at(resName);
        for(auto const &info : res.usage.used) {
            range.imageSubresourceRange.aspectMask |= info.traits.imageTraits.subresourceRange.aspectMask;
            range.imageSubresourceRange.levelCount = std::max(range.imageSubresourceRange.levelCount,
                info.traits.imageTraits.subresourceRange.baseMipLevel + info.traits.imageTraits.subresourceRange.levelCount);
            range.imageSubresourceRange.layerCount = std::max(range.imageSubresourceRange.layerCount,
                info.traits.imageTraits.subresourceRange.baseArrayLayer + info.traits.imageTraits.subresourceRange.layerCount);
            range.bufferSize = std::max(range.bufferSize, info.traits.bufferTraits.offset + info.traits.bufferTraits.size);
        }
    }

    return range;
}
static std::vector<ResourceState> processHistoryResource(PhysicalResourceInfo const &resource, _impl::RenderGraphImpl const &renderGraph) {
    TransitionResult result;
    result.newStates.emplace_back(ResourceState{
        .subrange = getFullRange(resource, renderGraph),
        .scope = { },
    });
    // The usages are sorted
    // It's like christmas came early!
    // Oh, never mind...
    for(auto const &resName : resource.used) {
        auto const &res = renderGraph.resources.at(resName);
        for(auto const &info : res.usage.used) {
            uint32_t queue = renderGraph.queueFamilies.indices.at(renderGraph.passes.at(info.name).queue);
            ResourceState newState = {
                .subrange = {
                    .imageSubresourceRange = info.traits.imageTraits.subresourceRange,
                    .bufferOffset = info.traits.bufferTraits.offset,
                    .bufferSize = info.traits.bufferTraits.size,
                },
                .scope = {
                    .layout = info.traits.imageTraits.layout,
                    .imageUsage = info.traits.imageTraits.usage,
                    .bufferUsage = info.traits.bufferTraits.usage,
                    .queueIndex = queue,
                    .access = info.traits.access,
                    .stages = info.traits.stages,
                },
            };
            result = transition(result.newStates, newState);
        }
    }

    return result.newStates;
}
using ResourceStates = std::map<uint32_t, std::vector<ResourceState>>;
static ResourceStates findInitialResourceState(_impl::RenderGraphImpl const &renderGraph) {
    ResourceStates result;

    for(auto const &passName : renderGraph.passStack) {
        auto &pass = renderGraph.passes.at(passName);

        for(auto const &info : pass.reads) {
            auto const &resource = renderGraph.getRes(info.name);
            if(result.contains(resource.physicalResourceId)) {
                continue;
            }
            auto const &physical = renderGraph.physicalResources.at(resource.physicalResourceId);
            if(info.history) {
                result[resource.physicalResourceId] = processHistoryResource(physical, renderGraph);
            } else {
                result[resource.physicalResourceId].emplace_back(ResourceState{
                    .subrange = getFullRange(physical, renderGraph),
                    .scope = { },
                });
            }
        }
        for(auto const &info : pass.writes) {
            auto const &resource = renderGraph.getRes(info.name);
            if(result.contains(resource.physicalResourceId)) {
                continue;
            }
            auto const &physical = renderGraph.physicalResources.at(resource.physicalResourceId);
            result[resource.physicalResourceId].emplace_back(ResourceState{
                .subrange = getFullRange(physical, renderGraph),
                .scope = { },
            });
        }
    }

    return result;
}

static void
processBarrier(ResourceUsage const &info, uint32_t queue, RenderPass &pass, ResourceStates &resourceState, _impl::RenderGraphImpl &renderGraph) {
    if(!info.traits.valid()) {
        RG_LOG_TRACE("  Ignoring \"{}\" barrier -> {}.", info.name, string_VkAccessFlags2(info.traits.access));
        return;
    }
    auto const &resource = renderGraph.getRes(info.name);

    ResourceState newState = {
        .subrange = {
            .imageSubresourceRange = info.traits.imageTraits.subresourceRange,
            .bufferOffset = info.traits.bufferTraits.offset,
            .bufferSize = info.traits.bufferTraits.size,
        },
        .scope = {
            .layout = info.traits.imageTraits.layout,
            .imageUsage = info.traits.imageTraits.usage,
            .bufferUsage = info.traits.bufferTraits.usage,
            .queueIndex = queue,
            .access = info.traits.access,
            .stages = info.traits.stages,
        },
    };
    auto &prevState = resourceState[resource.physicalResourceId];
    assert(!prevState.empty());

    auto t = transition(prevState, newState);
    prevState = t.newStates;

    for(auto const &diff : t.changedStates) {
        pass.barriers.emplace_back(Barrier{
            .resource = resource.name,
            .src = diff.scope,
            .dst = newState.scope,
            .subrange = diff.subrange,
        });
    }
}
static bool placeBarriers(_impl::RenderGraphImpl &renderGraph) {
    ZoneScoped;

    RG_LOG_TRACE("Placing barriers");

    ResourceStates resourceState = findInitialResourceState(renderGraph);

    for(auto const &passName : renderGraph.passStack) {
        auto &pass = renderGraph.passes.at(passName);
        pass.barriers.reserve(pass.reads.size() + pass.writes.size());
        uint32_t queue = renderGraph.queueFamilies.indices.at(pass.queue);

        for(auto const &info : pass.reads) {
            processBarrier(info, queue, pass, resourceState, renderGraph);
        }
        for(auto const &info : pass.writes) {
            processBarrier(info, queue, pass, resourceState, renderGraph);
        }
    }

#if RENDER_GRAPH_LOG
    for(auto const &passName : renderGraph.passStack) {
        auto const &barriers = renderGraph.passes.at(passName).barriers;
        if(!barriers.empty()) {
            RG_LOG_TRACE("  Barriers for pass \"{}\"", passName);
        } else {
            RG_LOG_TRACE("  No barriers for pass \"{}\"", passName);
        }
        for(auto const &barrier : barriers) {
            LOG_TRACE("  Resource \"{}\"", barrier.resource);
            LOG_TRACE("    Src queue {} access {} stages {}",
                barrier.src.queueIndex,
                string_VkAccessFlagBits2(barrier.src.access),
                string_VkPipelineStageFlags2(barrier.src.stages));
            LOG_TRACE("    Dst queue {} access {} stages {}",
                barrier.dst.queueIndex,
                string_VkAccessFlagBits2(barrier.dst.access),
                string_VkPipelineStageFlags2(barrier.dst.stages));
            if(barrier.dst.bufferUsage) {
                LOG_TRACE("    Offset {} size {}", barrier.subrange.bufferOffset, barrier.subrange.bufferSize);
                LOG_TRACE("    Src usage {}", string_VkBufferUsageFlags2(barrier.src.bufferUsage));
                LOG_TRACE("    Dst usage {}", string_VkBufferUsageFlags2(barrier.dst.bufferUsage));
            }
            if(barrier.dst.imageUsage) {
                LOG_TRACE("    Range aspect {} baseMipLevel {} levelCount {} baseArrayLayer {} layerCount {}",
                    string_VkImageAspectFlags(barrier.subrange.imageSubresourceRange.aspectMask),
                    barrier.subrange.imageSubresourceRange.baseMipLevel,
                    barrier.subrange.imageSubresourceRange.levelCount,
                    barrier.subrange.imageSubresourceRange.baseArrayLayer,
                    barrier.subrange.imageSubresourceRange.layerCount);
                LOG_TRACE("    Src usage {} layout {}", string_VkImageUsageFlags(barrier.src.imageUsage), string_VkImageLayout(barrier.src.layout));
                LOG_TRACE("    Dst usage {} layout {}", string_VkImageUsageFlags(barrier.dst.imageUsage), string_VkImageLayout(barrier.dst.layout));
            }
        }
    }
#endif

    return true;
}

RenderGraph egn::rg::buildRenderGraph(RenderGraphBuilder const &builder, void *data) {
    ZoneScoped;

    std::unique_ptr<_impl::RenderGraphImpl> renderGraph(new _impl::RenderGraphImpl);

    if(!setupRenderGraph(builder, data, *renderGraph)) {
        LOG_ERROR("Failed to set up render graph!");
        return RenderGraph(nullptr);
    }

    for(auto const &[_, pass] : renderGraph->passes) {
        if(pass.reads.empty() && pass.explicitPassDependencies.empty()) {
            if(!processPass(pass.name, *renderGraph, renderGraph->passes.size() * 4)) {
                LOG_ERROR("Failed to order render graph!");
                return RenderGraph(nullptr);
            }
        }
    }

#if RENDER_GRAPH_LOG
    RG_LOG_TRACE("Pass stack:");
    for(uint32_t i = 0; i < renderGraph->passStack.size(); ++i) {
        auto passName = renderGraph->passStack[i];
        auto const &pass = renderGraph->passes.at(passName);
        RG_LOG_TRACE("{:>2}) {}:", i, passName);
        std::string reads;
        for(auto const &info : pass.reads)
            reads.append(info.name).append("; ");
        if(reads.empty())
            reads = "none";
        RG_LOG_TRACE("  Reads: {}", reads);

        std::string writes;
        for(auto const &[name, traits] : pass.writes)
            writes.append(name).append("; ");
        if(writes.empty())
            writes = "none";
        RG_LOG_TRACE("  Writes: {}", writes);
    }
#endif

    if(renderGraph->passStack.empty()) {
        LOG_ERROR("Pass stack empty!");
    }

    calculateLifetimes(*renderGraph);
    aliasResources(*renderGraph);
    sortResourceUsage(*renderGraph);
    allocateResources(*renderGraph);

    if(!placeBarriers(*renderGraph)) {
        LOG_ERROR("Failed to build barriers!");
        return RenderGraph(nullptr);
    }

    return RenderGraph(renderGraph.release());
}
