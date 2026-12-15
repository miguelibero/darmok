#include "lua/mesh.hpp"
#include "lua/glm.hpp"
#include "lua/protobuf.hpp"
#include "lua/scene_serialize.hpp"
#include "lua/utils.hpp"
#include <bgfx/bgfx.h>
#include <cstddef>
#include <cstdint>
#include <darmok/data.hpp>
#include <darmok/material.hpp>
#include <darmok/mesh.hpp>
#include <darmok/mesh_core.hpp>
#include <darmok/protobuf/mesh.pb.h>
#include <darmok/protobuf/varying.pb.h>
#include <darmok/shape.hpp>
#include <darmok/texture.hpp>
#include <entt/entt.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_uint2.hpp>
#include <memory>
#include <utility>

namespace luabridge
{
    template <>
    struct Stack<darmok::MeshData::FillType> : Enum<darmok::MeshData::FillType>
    {
    };

    template <>
    struct Stack<darmok::MeshData::LineType> : Enum<darmok::MeshData::LineType>
    {
    };

    template <>
    struct Stack<darmok::Mesh::Type> : Enum<darmok::Mesh::Type>
    {
    };
} // namespace luabridge

namespace darmok
{
    void LuaMesh::bind(lua_State* L)
    {
        LuaUtils::newEnum<Mesh::Type>(L, "MeshType");
        LuaUtils::newEnum<MeshData::FillType>(L, "MeshFillType");
        LuaUtils::newEnum<MeshData::LineType>(L, "LineMeshType");

        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<MeshConfig>("MeshConfig", luaClassOptions);
            cls.addConstructor<void()>();
            cls.addProperty("type", &MeshConfig::type, &MeshConfig::type);
            cls.addProperty("index32", &MeshConfig::index32, &MeshConfig::index32);
        }

        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<Mesh>("Mesh", luaClassOptions);
            cls.addConstructorFrom<std::shared_ptr<Mesh>>([](const Mesh::Definition& def)
            {
                auto mesh = LuaUtils::unwrapExpected(Mesh::load(def));
                return std::make_shared<Mesh>(std::move(mesh));
            });
            cls.addFunction("__tostring", &Mesh::toString);
            cls.addProperty("vertex_layout", &Mesh::getVertexLayout);
            cls.addProperty("vertex_handle_index", &Mesh::getVertexHandleIndex);
            cls.addFunction("empty", &Mesh::empty);
            cls.addFunction("update_vertices", [](Mesh& m, const std::string& data)
            {
                LuaUtils::unwrapExpected(m.updateVertices(DataView{data}));
            }, [](Mesh& m, const std::string& data, uint32_t offset)
            {
                LuaUtils::unwrapExpected(m.updateVertices(DataView{data}, offset));
            });
            cls.addFunction("update_indices", [](Mesh& m, const std::string& data)
            {
                LuaUtils::unwrapExpected(m.updateIndices(DataView{data}));
            }, [](Mesh& m, const std::string& data, uint32_t offset)
            {
                LuaUtils::unwrapExpected(m.updateIndices(DataView{data}, offset));
            });
        }

        {
            auto src = luabridge::getGlobalNamespace(L).beginClass<Mesh::Source>("MeshSource", luaClassOptions);
            src.addConstructor(luaFactory<Mesh::Source>(&Mesh::createSource));
            src.addStaticFunction("get_scene_asset", [](LuaSceneDefinition& scene, const std::string& path)
            {
                return scene.getAsset<Mesh::Source>(path);
            });
            LuaProtobufUtils::basicProperties<Mesh::Source>(src);
            LuaProtobufUtils::messageProperty<Mesh::Source, protobuf::DataMeshSource>(src, "data");
            LuaProtobufUtils::messageProperty<Mesh::Source, protobuf::CubeMeshSource>(src, "cube");
            LuaProtobufUtils::messageProperty<Mesh::Source, protobuf::SphereMeshSource>(src, "sphere");
            LuaProtobufUtils::messageProperty<Mesh::Source, protobuf::CapsuleMeshSource>(src, "capsule");
            LuaProtobufUtils::messageProperty<Mesh::Source, protobuf::RectangleMeshSource>(src, "rectangle");
        }

        {
            auto def = luabridge::getGlobalNamespace(L).beginClass<Mesh::Definition>("MeshDefinition", luaClassOptions);
            def.addConstructor(luaFactory<Mesh::Definition>(&Mesh::createDefinition));
            def.addStaticFunction("get_scene_asset", [](LuaSceneDefinition& scene, const std::string& path)
            {
                return scene.getAsset<Mesh::Definition>(path);
            });
            LuaProtobufUtils::basicProperties<Mesh::Definition>(def);
            LuaProtobufUtils::messageProperty<Mesh::Definition, protobuf::VertexLayout>(def, "layout");
            LuaProtobufUtils::convertProperty<Mesh::Definition, BoundingBox>(def, "bounds");
        }

        auto cls = luabridge::getGlobalNamespace(L).beginClass<MeshData>("MeshData", luaClassOptions);
        cls.addConstructor<void(),
                           void(const Cube&),
                           void(const Sphere&),
                           void(const Sphere&, int),
                           void(const Capsule&),
                           void(const Capsule&, int),
                           void(const Rectangle&),
                           void(const Rectangle&, MeshData::FillType),
                           void(const Ray&),
                           void(const Line&),
                           void(const Line&, MeshData::LineType),
                           void(const Triangle&)>();
        cls.addStaticFunction("new_cube", []
        {
            return MeshData(Cube());
        }, [](const glm::vec3& size)
        {
            return MeshData(Cube(size));
        });
        cls.addStaticFunction("new_sphere", []
        {
            return MeshData(Sphere());
        });
        cls.addStaticFunction("new_capsule", []
        {
            return MeshData(Capsule());
        });
        cls.addStaticFunction("new_rectangle", []
        {
            return MeshData{Rectangle{}};
        }, [](const glm::uvec2& size)
        {
            return MeshData{Rectangle{size}};
        }, [](const glm::uvec2& size, MeshData::FillType type)
        {
            return MeshData{Rectangle{size}, type};
        }, [](const glm::vec2& size)
        {
            return MeshData{Rectangle{size}};
        }, [](const glm::vec2& size, MeshData::FillType type)
        {
            return MeshData{Rectangle{size}, type};
        }, [](MeshData::FillType type)
        {
            return MeshData{Rectangle{}, type};
        });
        cls.addStaticFunction("new_arrow", []
        {
            return MeshData{Line{}, Mesh::Definition::Arrow};
        });
        cls.addProperty("default_vertex_layout", [](const MeshData& /*data*/)
        {
            return MeshData::getDefaultVertexLayout();
        });
        cls.addFunction("create_mesh", [](const MeshData& data, const bgfx::VertexLayout& vertexLayout)
        {
            auto mesh = LuaUtils::unwrapExpected(data.createMesh(vertexLayout));
            return std::make_shared<Mesh>(std::move(mesh));
        }, [](const MeshData& data, const bgfx::VertexLayout& vertexLayout, const MeshConfig& config)
        {
            auto mesh = LuaUtils::unwrapExpected(data.createMesh(vertexLayout, config));
            return std::make_shared<Mesh>(std::move(mesh));
        });
        cls.addFunction("subdivide_density", &MeshData::subdivideDensity);
        cls.addFunction("subdivide", luaSetter(&MeshData::subdivide), [](MeshData& data)
        {
            data.subdivide();
        });
    }
} // namespace darmok
