#include "lua/glm.hpp"
#include "lua/protobuf.hpp"
#include "lua/shape.hpp"
#include <LuaBridge/Array.h>
#include <LuaBridge/Vector.h>
#include <cstddef>
#include <darmok/glm_serialize.hpp>
#include <darmok/protobuf/math.pb.h>
#include <darmok/shape.hpp>
#include <darmok/stream.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <utility>

namespace darmok
{
    void LuaShape::bind(lua_State* L)
    {
        bindRectangle(L);
        bindCube(L);
        bindSphere(L);
        bindTriangle(L);
        bindPolygon(L);
        bindPlane(L);
        bindCapsule(L);
        bindRay(L);
        bindLine(L);
        bindBoundingBox(L);
        bindFrustum(L);
        bindGrid(L);
    }

    void LuaShape::bindRectangle(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            {
                auto def = luabridge::getGlobalNamespace(L).beginClass<Rectangle::Definition>("RectangleDefinition", luaClassOptions);
                def.addConstructor(luaFactory<Rectangle::Definition>(&Rectangle::createDefinition));
                LuaProtobufUtils::basicProperties<Rectangle::Definition>(def);
                LuaProtobufUtils::convertProperty<Rectangle::Definition, glm::vec2, protobuf::Vec2>(def, "size");
                LuaProtobufUtils::convertProperty<Rectangle::Definition, glm::vec2, protobuf::Vec2>(def, "origin");
            }

            auto cls = luabridge::getGlobalNamespace(L).beginClass<Rectangle>("Rectangle", luaClassOptions);
            cls.addConstructor(
                luaConstructor<Rectangle>(),
                luaConstructor<Rectangle, const Rectangle::Definition&>(),
                luaConstructor<Rectangle, const LuaTableBroadcastArg<glm::vec2>&>(),
                luaConstructor<Rectangle, const LuaTableBroadcastArg<glm::vec2>&, const glm::vec2&>());
            cls.addProperty("size", &Rectangle::size, &Rectangle::size);
            cls.addProperty("origin", &Rectangle::origin, &Rectangle::origin);
            cls.addFunction("to_lines", &Rectangle::toLines);
            cls.addFunction("__tostring", &Rectangle::toString);
        });
    }

    void LuaShape::bindCube(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            {
                auto def = luabridge::getGlobalNamespace(L).beginClass<Cube::Definition>("CubeDefinition", luaClassOptions);
                def.addConstructor(luaFactory<Cube::Definition>(&Cube::createDefinition));
                LuaProtobufUtils::basicProperties<Cube::Definition>(def);
                LuaProtobufUtils::convertProperty<Cube::Definition, glm::vec3, protobuf::Vec3>(def, "size");
                LuaProtobufUtils::convertProperty<Cube::Definition, glm::vec3, protobuf::Vec3>(def, "origin");
            }

            auto cls = luabridge::getGlobalNamespace(L).beginClass<Cube>("Cube", luaClassOptions);
            cls.addConstructor(
                luaConstructor<Cube>(),
                luaConstructor<Cube, const BoundingBox&>(),
                luaConstructor<Cube, const Cube::Definition&>(),
                luaConstructor<Cube, const LuaTableBroadcastArg<glm::vec3>&>(),
                luaConstructor<Cube, const LuaTableBroadcastArg<glm::vec3>&, const glm::vec3&>());
            cls.addProperty("size", &Cube::size, &Cube::size);
            cls.addProperty("origin", &Cube::origin, &Cube::origin);
            cls.addFunction("__tostring", &Cube::toString);
        });
    }

    void LuaShape::bindSphere(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            {
                auto def = luabridge::getGlobalNamespace(L).beginClass<Sphere::Definition>("SphereDefinition", luaClassOptions);
                def.addConstructor(luaFactory<Sphere::Definition>(&Sphere::createDefinition));
                LuaProtobufUtils::basicProperties<Sphere::Definition>(def);
                LuaProtobufUtils::convertProperty<Sphere::Definition, glm::vec3, protobuf::Vec3>(def, "origin");
            }

            auto cls = luabridge::getGlobalNamespace(L).beginClass<Sphere>("Sphere", luaClassOptions);
            cls.addConstructor(
                luaConstructor<Sphere>(),
                luaConstructor<Sphere, const glm::vec3&>(),
                luaConstructor<Sphere, const Sphere::Definition&>(),
                luaConstructor<Sphere, float>(),
                luaConstructor<Sphere, float, const glm::vec3&>(),
                luaConstructor<Sphere, const glm::vec3&, float>());
            cls.addProperty("radius", &Sphere::radius, &Sphere::radius);
            cls.addProperty("origin", &Sphere::origin, &Sphere::origin);
            cls.addFunction("__tostring", &Sphere::toString);
        });
    }

    void LuaShape::bindTriangle(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<Triangle>("Triangle", luaClassOptions);
            cls.addConstructor(
                luaConstructor<Triangle, const Triangle::Vertices&>(),
                luaConstructor<Triangle, const Triangle::Definition&>(),
                luaConstructor<Triangle, const glm::vec3&, const glm::vec3&, const glm::vec3&>());
            cls.addProperty("vertices", &Triangle::vertices, &Triangle::vertices);
            cls.addFunction("__tostring", &Triangle::toString);
        });
    }

    void LuaShape::bindPolygon(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<Polygon>("Polygon", luaClassOptions);
            cls.addConstructor(
                luaConstructor<Polygon>(),
                luaConstructor<Polygon, const Polygon::Definition&>(),
                luaFactory<Polygon>([](const LuaTableRefArg& table)
            {
                Polygon poly;
                size_t const count = table->length();
                poly.triangles.resize(count);
                for(size_t i = 0; i < count; i++)
                {
                    LuaRef const elm = table.ref[i + 1];
                    auto& tri = poly.triangles[i];
                    if(elm.isUserdata())
                    {
                        tri = elm.cast<Triangle>().valueOr(Triangle{});
                        continue;
                    }
                    LuaGlm::tableInit(tri.vertices[0], LuaRef{elm[1]});
                    LuaGlm::tableInit(tri.vertices[1], LuaRef{elm[2]});
                    LuaGlm::tableInit(tri.vertices[2], LuaRef{elm[3]});
                }
                return poly;
            }));
            cls.addProperty("triangles", &Polygon::triangles, &Polygon::triangles);
            cls.addProperty("origin", &Polygon::origin, &Polygon::origin);
            cls.addFunction("__tostring", &Polygon::toString);
        });
    }

    void LuaShape::bindPlane(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<Plane>("Plane", luaClassOptions);
            cls.addConstructor(
                luaConstructor<Plane>(),
                luaConstructor<Plane, const Plane::Definition&>(),
                luaConstructor<Plane, const glm::vec3&>(),
                luaConstructor<Plane, const glm::vec3&, float>());
            cls.addProperty("normal", &Plane::normal, &Plane::normal);
            cls.addProperty("distance", &Plane::distance, &Plane::distance);
            cls.addFunction("signed_distance_to", &Plane::signedDistanceTo);
            cls.addProperty("origin", &Plane::getOrigin);
            cls.addProperty("along", &Plane::getAlong);
            cls.addFunction("__mul", [](const Plane& plane, const glm::mat4& trans)
            {
                return plane * trans;
            });
            cls.addFunction("__tostring", &Plane::toString);
        });
    }

    void LuaShape::bindCapsule(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            {
                auto def = luabridge::getGlobalNamespace(L).beginClass<Capsule::Definition>("CapsuleDefinition", luaClassOptions);
                def.addConstructor(luaFactory<Capsule::Definition>(&Capsule::createDefinition));
                LuaProtobufUtils::basicProperties<Capsule::Definition>(def);
                LuaProtobufUtils::convertProperty<Capsule::Definition, glm::vec3, protobuf::Vec3>(def, "origin");
            }

            auto cls = luabridge::getGlobalNamespace(L).beginClass<Capsule>("Capsule", luaClassOptions);
            cls.addConstructor(
                luaConstructor<Capsule>(),
                luaConstructor<Capsule, const Capsule::Definition&>(),
                luaConstructor<Capsule, float>(),
                luaConstructor<Capsule, float, float>());
            cls.addProperty("cylinder_height", &Capsule::cylinderHeight, &Capsule::cylinderHeight);
            cls.addProperty("radius", &Capsule::radius, &Capsule::radius);
            cls.addProperty("origin", &Capsule::origin, &Capsule::origin);
            cls.addFunction("__tostring", &Capsule::toString);
        });
    }

} // namespace darmok
