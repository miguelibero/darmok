#include "lua/render_chain.hpp"
#include "lua/glm.hpp"
#include "lua/utils.hpp"
#include <darmok/optional_ref.hpp>
#include <darmok/program.hpp>
#include <darmok/render_chain.hpp>
#include <darmok/texture.hpp>
#include <darmok/uniform.hpp>
#include <functional>
#include <glm/ext/vector_uint2.hpp>
#include <memory>
#include <string>
#include <utility>

namespace darmok
{
    void LuaFrameBuffer::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<FrameBuffer>("FrameBuffer", luaClassOptions);
        cls.addConstructorFrom<std::shared_ptr<FrameBuffer>>([](const LuaTableBroadcastArg<glm::uvec2>& size)
        {
            auto fb = LuaUtils::unwrapExpected(FrameBuffer::load(size));
            return std::make_shared<FrameBuffer>(std::move(fb));
        });
        cls.addProperty("texture", &FrameBuffer::getTexture);
        cls.addProperty("size", &FrameBuffer::getSize);
        cls.addProperty("depth_texture", &FrameBuffer::getDepthTexture);
    }

    const FrameBuffer* LuaRenderChain::getInput(const RenderChain& chain)
    {
        return chain.getInput().ptr();
    }

    void LuaRenderChain::bind(lua_State* L)
    {
        LuaFrameBuffer::bind(L);
        LuaScreenSpaceRenderPass::bind(L);
        auto cls = luabridge::getGlobalNamespace(L).beginClass<RenderChain>("RenderChain", luaClassOptions);
        cls.addProperty("output", &RenderChain::getOutput, [](RenderChain& chain, const std::shared_ptr<FrameBuffer>& fb)
        {
            LuaUtils::unwrapExpected(chain.setOutput(fb));
        });
        cls.addProperty("input", &LuaRenderChain::getInput);
        cls.addFunction("remove_step", [](RenderChain& chain, const IRenderChainStep& step)
        {
            return LuaUtils::unwrapExpected(chain.removeStep(step));
        });
    }

    ScreenSpaceRenderPass* LuaScreenSpaceRenderPass::addChainStep1(RenderChain& chain, const std::shared_ptr<Program>& prog)
    {
        return &LuaUtils::unwrapExpected(chain.addStep<ScreenSpaceRenderPass>(prog)).get();
    }

    ScreenSpaceRenderPass* LuaScreenSpaceRenderPass::addChainStep2(RenderChain& chain, const std::shared_ptr<Program>& prog, const std::string& name)
    {
        return &LuaUtils::unwrapExpected(chain.addStep<ScreenSpaceRenderPass>(prog, name)).get();
    }

    ScreenSpaceRenderPass* LuaScreenSpaceRenderPass::addChainStep3(RenderChain& chain, const std::shared_ptr<Program>& prog, const std::string& name, int priority)
    {
        return &LuaUtils::unwrapExpected(chain.addStep<ScreenSpaceRenderPass>(prog, name, priority)).get();
    }

    ScreenSpaceRenderPass* LuaScreenSpaceRenderPass::addChainStep4(RenderChain& chain, const std::shared_ptr<Program>& prog, int priority)
    {
        return &LuaUtils::unwrapExpected(chain.addStep<ScreenSpaceRenderPass>(prog, "", priority)).get();
    }

    void LuaScreenSpaceRenderPass::bind(lua_State* L)
    {
        auto cls = luabridge::getGlobalNamespace(L).beginClass<ScreenSpaceRenderPass>("ScreenSpaceRenderPass", luaClassOptions);
        cls.addStaticFunction("add_chain_step", LuaScreenSpaceRenderPass::addChainStep1, LuaScreenSpaceRenderPass::addChainStep2, LuaScreenSpaceRenderPass::addChainStep3, LuaScreenSpaceRenderPass::addChainStep4);
        cls.addFunction("set_texture", &ScreenSpaceRenderPass::setTexture);
        cls.addFunction("set_uniform", [](ScreenSpaceRenderPass& pass, const std::string& name, const LuaRef& value) -> ScreenSpaceRenderPass&
        {
            if(value.isNil())
            {
                pass.setUniform(name, std::nullopt);
                return pass;
            }
            if(auto vec = value.cast<glm::vec4>())
            {
                std::optional<UniformValue> uniform;
                uniform.emplace(UniformValue::Variant{*vec});
                pass.setUniform(name, std::move(uniform));
                return pass;
            }
            if(auto mat = value.cast<glm::mat4>())
            {
                std::optional<UniformValue> uniform;
                uniform.emplace(UniformValue::Variant{*mat});
                pass.setUniform(name, std::move(uniform));
                return pass;
            }
            if(auto mat = value.cast<glm::mat3>())
            {
                std::optional<UniformValue> uniform;
                uniform.emplace(UniformValue::Variant{*mat});
                pass.setUniform(name, std::move(uniform));
                return pass;
            }
            throw LuaError{"invalid uniform value, expected vec4, mat3, mat4 or nil"};
        });
    }
} // namespace darmok