#include "lua/program.hpp"
#include "lua/protobuf.hpp"
#include "lua/scene_serialize.hpp"
#include "lua/utils.hpp"
#include <bgfx/bgfx.h>
#include <darmok/program.hpp>
#include <darmok/protobuf/program.pb.h>
#include <darmok/protobuf/varying.pb.h>
#include <memory>
#include <utility>

namespace luabridge
{
    template <>
    struct Stack<darmok::Program::Standard::Type> : Enum<darmok::Program::Standard::Type>
    {
    };
} // namespace luabridge

namespace darmok
{
    void LuaProgram::bind(lua_State* L)
    {
        {
            luabridge::getGlobalNamespace(L).beginClass<bgfx::VertexLayout>("BgfxVertexLayout", luaClassOptions);
        }

        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<Program>("Program", luaClassOptions);
            cls.addConstructorFrom<std::shared_ptr<Program>>([](const Program::Definition& def)
            {
                auto result = Program::load(def);
                auto prog = LuaUtils::unwrapExpected(std::move(result));
                return std::make_shared<Program>(std::move(prog));
            });
            cls.addProperty("vertex_layout", [](const Program& prog)
            {
                return prog.getVertexLayout();
            });
        }
        LuaUtils::newEnum<Program::Standard::Type>(L, "StandardProgramType");
        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<StandardProgramLoader>("StandardProgramLoader", luaClassOptions);
            cls.addStaticFunction("load", [](StandardProgramLoader::Type type)
            {
                return LuaUtils::unwrapExpected(StandardProgramLoader::load(type));
            });
            cls.addStaticFunction("load_definition", [](StandardProgramLoader::Type type)
            {
                return LuaUtils::unwrapExpected(StandardProgramLoader::loadDefinition(type));
            });
        }

        {
            LuaProtobufUtils::beginClass<protobuf::VertexAttribute>(L, "VertexAttribute");
            LuaProtobufUtils::beginClass<protobuf::FragmentAttribute>(L, "FragmentAttribute");

            {
                auto def = LuaProtobufUtils::beginClass<protobuf::VertexLayout>(L, "VertexLayout");
                LuaProtobufUtils::messageProperty<protobuf::VertexLayout, protobuf::VertexAttribute>(def, "attributes");
            }

            {
                auto def = LuaProtobufUtils::beginClass<protobuf::FragmentLayout>(L, "FragmentLayout");
                LuaProtobufUtils::messageProperty<protobuf::FragmentLayout, protobuf::FragmentAttribute>(def, "attributes");
            }

            {
                auto def = LuaProtobufUtils::beginClass<protobuf::Varying>(L, "Varying");
                LuaProtobufUtils::messageProperty<protobuf::Varying, protobuf::VertexLayout>(def, "vertex");
                LuaProtobufUtils::messageProperty<protobuf::Varying, protobuf::FragmentLayout>(def, "fragment");
            }
        }

        {
            auto src = luabridge::getGlobalNamespace(L).beginClass<Program::Source>("ProgramSource", luaClassOptions);
            src.addConstructor(luaFactory<Program::Source>(&Program::createSource));
            src.addStaticFunction("get_scene_asset", [](LuaSceneDefinition& scene, const std::string& path)
            {
                return scene.getAsset<Program::Source>(path);
            });
            LuaProtobufUtils::basicProperties<Program::Source>(src);
            LuaProtobufUtils::messageProperty<Program::Source, protobuf::Varying>(src, "varying");
        }

        LuaProtobufUtils::beginClass<protobuf::Shader>(L, "ShaderDefinition");
        LuaProtobufUtils::beginClass<protobuf::RendererProgram>(L, "RendererProgramDefinition");

        {
            auto def = luabridge::getGlobalNamespace(L).beginClass<Program::Definition>("ProgramDefinition", luaClassOptions);
            def.addConstructor(luaFactory<Program::Definition>(&Program::createDefinition));
            def.addStaticFunction("get_scene_asset", [](LuaSceneDefinition& scene, const std::string& path)
            {
                return scene.getAsset<Program::Definition>(path);
            });
            LuaProtobufUtils::basicProperties<Program::Definition>(def);
            LuaProtobufUtils::messageProperty<Program::Definition, protobuf::RendererProgram>(def, "renderers");
            LuaProtobufUtils::messageProperty<Program::Definition, protobuf::Varying>(def, "varying");
        }
    }

} // namespace darmok
