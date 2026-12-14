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
                def.addConstructor(luaFactory<Rectangle::Definition>([]
                {
                    return Rectangle::createDefinition();
                }));
                LuaProtobufBinding{std::move(def)}
                    .convertProtobufProperty<glm::vec2, protobuf::Vec2>("size")
                    .convertProtobufProperty<glm::vec2, protobuf::Vec2>("origin");
            }

            auto cls = luabridge::getGlobalNamespace(L).beginClass<Rectangle>("Rectangle", luaClassOptions);
            cls.addConstructor(
                luaConstructor<Rectangle>(),
                luaConstructor<Rectangle, const Rectangle::Definition&>(),
                luaConstructor<Rectangle, const LuaTableBroadcastArg<glm::vec2>&>(),
                luaConstructor<Rectangle, const LuaTableBroadcastArg<glm::vec2>&, const glm::vec2&>());
            luaAdd(cls, "size", &Rectangle::size);
            luaAdd(cls, "origin", &Rectangle::origin);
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
                def.addConstructor(luaFactory<Cube::Definition>([]
                {
                    return Cube::createDefinition();
                }));
                LuaProtobufBinding{std::move(def)}
                    .convertProtobufProperty<glm::vec3, protobuf::Vec3>("size")
                    .convertProtobufProperty<glm::vec3, protobuf::Vec3>("origin");
            }

            auto cls = luabridge::getGlobalNamespace(L).beginClass<Cube>("Cube", luaClassOptions);
            cls.addConstructor(
                luaConstructor<Cube>(),
                luaConstructor<Cube, const BoundingBox&>(),
                luaConstructor<Cube, const Cube::Definition&>(),
                luaConstructor<Cube, const LuaTableBroadcastArg<glm::vec3>&>(),
                luaConstructor<Cube, const LuaTableBroadcastArg<glm::vec3>&, const glm::vec3&>());
            luaAdd(cls, "size", &Cube::size);
            luaAdd(cls, "origin", &Cube::origin);
            cls.addFunction("__tostring", &Cube::toString);
        });
    }

    void LuaShape::bindSphere(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            {
                auto def = luabridge::getGlobalNamespace(L).beginClass<Sphere::Definition>("SphereDefinition", luaClassOptions);
                def.addConstructor(luaFactory<Sphere::Definition>([]
                {
                    return Sphere::createDefinition();
                }));
                LuaProtobufBinding{std::move(def)}
                    .convertProtobufProperty<glm::vec3, protobuf::Vec3>("origin");
            }

            auto cls = luabridge::getGlobalNamespace(L).beginClass<Sphere>("Sphere", luaClassOptions);
            cls.addConstructor(
                luaConstructor<Sphere>(),
                luaConstructor<Sphere, const glm::vec3&>(),
                luaConstructor<Sphere, const Sphere::Definition&>(),
                luaConstructor<Sphere, float>(),
                luaConstructor<Sphere, float, const glm::vec3&>(),
                luaConstructor<Sphere, const glm::vec3&, float>());
            luaAdd(cls, "radius", &Sphere::radius);
            luaAdd(cls, "origin", &Sphere::origin);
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
            luaAdd(cls, "vertices", &Triangle::vertices);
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
            luaAdd(cls, "triangles", &Polygon::triangles);
            luaAdd(cls, "origin", &Polygon::origin);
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
            luaAdd(cls, "normal", &Plane::normal);
            luaAdd(cls, "distance", &Plane::distance);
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
                def.addConstructor(luaFactory<Capsule::Definition>([]
                {
                    return Capsule::createDefinition();
                }));
                LuaProtobufBinding{std::move(def)}
                    .convertProtobufProperty<glm::vec3, protobuf::Vec3>("origin");
            }

            auto cls = luabridge::getGlobalNamespace(L).beginClass<Capsule>("Capsule", luaClassOptions);
            cls.addConstructor(
                luaConstructor<Capsule>(),
                luaConstructor<Capsule, const Capsule::Definition&>(),
                luaConstructor<Capsule, float>(),
                luaConstructor<Capsule, float, float>());
            luaAdd(cls, "cylinder_height", &Capsule::cylinderHeight);
            luaAdd(cls, "radius", &Capsule::radius);
            luaAdd(cls, "origin", &Capsule::origin);
            cls.addFunction("__tostring", &Capsule::toString);
        });
    }

} // namespace darmok
