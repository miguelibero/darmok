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
            // opaque type returned by the vertex layout properties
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
            LuaProtobufBinding<protobuf::VertexAttribute>{L, "VertexAttribute"};
            LuaProtobufBinding<protobuf::FragmentAttribute>{L, "FragmentAttribute"};

            LuaProtobufBinding<protobuf::VertexLayout>{L, "VertexLayout"}
                .protobufProperty<protobuf::VertexAttribute>("attributes");

            LuaProtobufBinding<protobuf::FragmentLayout>{L, "FragmentLayout"}
                .protobufProperty<protobuf::FragmentAttribute>("attributes");

            LuaProtobufBinding<protobuf::Varying>{L, "Varying"}
                .protobufProperty<protobuf::VertexLayout>("vertex")
                .protobufProperty<protobuf::FragmentLayout>("fragment");
        }

        {
            auto src = luabridge::getGlobalNamespace(L).beginClass<Program::Source>("ProgramSource", luaClassOptions);
            src.addConstructor(luaFactory<Program::Source>([]
            {
                return Program::createSource();
            }));
            luaAdd(src, "get_scene_asset", [](LuaSceneDefinition& scene, const std::string& path)
            {
                return scene.getAsset<Program::Source>(path);
            });
            LuaProtobufBinding{std::move(src)}
                .protobufProperty<protobuf::Varying>("varying");
        }

        LuaProtobufBinding<protobuf::Shader>{L, "ShaderDefinition"};
        LuaProtobufBinding<protobuf::RendererProgram>{L, "RendererProgramDefinition"};

        {
            auto def = luabridge::getGlobalNamespace(L).beginClass<Program::Definition>("ProgramDefinition", luaClassOptions);
            def.addConstructor(luaFactory<Program::Definition>([]
            {
                return Program::createDefinition();
            }));
            luaAdd(def, "get_scene_asset", [](LuaSceneDefinition& scene, const std::string& path)
            {
                return scene.getAsset<Program::Definition>(path);
            });
            LuaProtobufBinding{std::move(def)}
                .protobufProperty<protobuf::RendererProgram>("renderers")
                .protobufProperty<protobuf::Varying>("varying");
        }
    }

} // namespace darmok
