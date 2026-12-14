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
                luaFactory<Rectangle>([]
            {
                return Rectangle{};
            }),
                luaFactory<Rectangle>([](const Rectangle::Definition& def)
            {
                return Rectangle{def};
            }),
                luaFactory<Rectangle>([](const LuaTableBroadcastArg<glm::vec2>& size)
            {
                return Rectangle{size};
            }),
                luaFactory<Rectangle>([](const LuaTableBroadcastArg<glm::vec2>& size, const LuaTableArg<glm::vec2>& origin)
            {
                return Rectangle{size, origin};
            }));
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
                luaFactory<Cube>([]
            {
                return Cube{};
            }),
                luaFactory<Cube>([](const BoundingBox& bbox)
            {
                return Cube{bbox};
            }),
                luaFactory<Cube>([](const Cube::Definition& def)
            {
                return Cube{def};
            }),
                luaFactory<Cube>([](const LuaTableBroadcastArg<glm::vec3>& size)
            {
                return Cube{size};
            }),
                luaFactory<Cube>([](const LuaTableBroadcastArg<glm::vec3>& size, const LuaTableArg<glm::vec3>& origin)
            {
                return Cube{size, origin};
            }));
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
                luaFactory<Sphere>([]
            {
                return Sphere();
            }),
                luaFactory<Sphere>([](const LuaTableArg<glm::vec3>& origin)
            {
                return Sphere{origin};
            }),
                luaFactory<Sphere>([](const Sphere::Definition& def)
            {
                return Sphere{def};
            }),
                luaFactory<Sphere>([](float radius)
            {
                return Sphere{radius};
            }),
                luaFactory<Sphere>([](float radius, const LuaTableArg<glm::vec3>& origin)
            {
                return Sphere{radius, origin};
            }),
                luaFactory<Sphere>([](const LuaTableArg<glm::vec3>& origin, float radius)
            {
                return Sphere{origin, radius};
            }));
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
                luaFactory<Triangle>([](const Triangle::Vertices& vertices)
            {
                return Triangle{vertices};
            }),
                luaFactory<Triangle>([](const Triangle::Definition& def)
            {
                return Triangle{def};
            }),
                luaFactory<Triangle>([](const LuaTableArg<glm::vec3>& p1, const LuaTableArg<glm::vec3>& p2, const LuaTableArg<glm::vec3>& p3)
            {
                return Triangle{p1, p2, p3};
            }));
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
                luaFactory<Polygon>([]
            {
                return Polygon{};
            }),
                luaFactory<Polygon>([](const Polygon::Definition& def)
            {
                return Polygon{def};
            }),
                luaFactory<Polygon>([](const LuaTableRefArg& table)
            {
                // the elements can be triangles or tables of 3 vertices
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
                luaFactory<Plane>([]
            {
                return Plane{};
            }),
                luaFactory<Plane>([](const Plane::Definition& def)
            {
                return Plane{def};
            }),
                luaFactory<Plane>([](const LuaTableArg<glm::vec3>& normal)
            {
                return Plane{normal};
            }),
                luaFactory<Plane>([](const LuaTableArg<glm::vec3>& normal, float distance)
            {
                return Plane{normal, distance};
            }));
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
                luaFactory<Capsule>([]
            {
                return Capsule{};
            }),
                luaFactory<Capsule>([](const Capsule::Definition& def)
            {
                return Capsule{def};
            }),
                luaFactory<Capsule>([](float cylinderHeight)
            {
                return Capsule{cylinderHeight};
            }),
                luaFactory<Capsule>([](float cylinderHeight, float radius)
            {
                return Capsule{cylinderHeight, radius};
            }));
            luaAdd(cls, "cylinder_height", &Capsule::cylinderHeight);
            luaAdd(cls, "radius", &Capsule::radius);
            luaAdd(cls, "origin", &Capsule::origin);
            cls.addFunction("__tostring", &Capsule::toString);
        });
    }

} // namespace darmok
