#include "lua/glm.hpp"
#include "lua/protobuf.hpp"
#include "lua/scene_serialize.hpp"
#include "lua/shape.hpp"
#include <LuaBridge/Array.h>
#include <LuaBridge/Vector.h>
#include <darmok/glm_serialize.hpp>
#include <darmok/protobuf/math.pb.h>
#include <darmok/shape.hpp>
#include <darmok/stream.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_uint2.hpp>
#include <optional>
#include <utility>

namespace darmok
{
    void LuaShape::bindRay(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            {
                auto cls = luabridge::getGlobalNamespace(L).beginClass<NormalIntersection>("NormalIntersection", luaClassOptions);
                cls.addConstructor<void()>();
                luaAdd(cls, "position", &NormalIntersection::position);
                luaAdd(cls, "normal", &NormalIntersection::normal);
                cls.addFunction("__tostring", &NormalIntersection::toString);
            }
            {
                auto cls = luabridge::getGlobalNamespace(L).beginClass<DistanceIntersection>("DistanceIntersection", luaClassOptions);
                cls.addConstructor<void()>();
                luaAdd(cls, "position", &DistanceIntersection::position);
                luaAdd(cls, "distance", &DistanceIntersection::distance);
                cls.addFunction("__tostring", &DistanceIntersection::toString);
            }

            auto cls = luabridge::getGlobalNamespace(L).beginClass<Ray>("Ray", luaClassOptions);
            cls.addConstructor(
                luaFactory<Ray>([]
            {
                return Ray{};
            }),
                luaFactory<Ray>([](const LuaTableArg<glm::vec3>& origin, const LuaTableArg<glm::vec3>& dir)
            {
                return Ray{origin, dir};
            }));
            cls.addStaticFunction("from_positions", [](const LuaTableArg<glm::vec3>& vsrc, const LuaTableArg<glm::vec3>& vdst)
            {
                auto const src = vsrc.value;
                auto const dst = vdst.value;
                return Ray{src, dst - src};
            });
            luaAdd(cls, "direction", &Ray::direction);
            luaAdd(cls, "origin", &Ray::origin);
            cls.addFunction("__mul", [](const Ray& ray, float dist)
            {
                return ray * dist;
            }, [](const Ray& ray, const glm::mat4& trans)
            {
                return ray * trans;
            });
            cls.addStaticFunction("unproject", &Ray::unproject);
            luaAdd(cls, "intersect", [](const Ray& ray, const Plane& plane)
            {
                return ray.intersect(plane);
            }, [](const Ray& ray, const Sphere& sphere)
            {
                return ray.intersect(sphere);
            });
            cls.addFunction("intersect_normal", &Ray::intersectNormal);
            cls.addFunction("reverse", [](Ray& ray)
            {
                return &ray.reverse();
            });
            cls.addFunction("to_line", &Ray::toLine);
            cls.addFunction("__tostring", &Ray::toString);
        });
    }

    void LuaShape::bindLine(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<Line>("Line", luaClassOptions);
            cls.addConstructor(
                luaFactory<Line>([]
            {
                return Line{};
            }),
                luaFactory<Line>([](const Line::Points& points)
            {
                return Line{points};
            }),
                luaFactory<Line>([](const LuaTableArg<glm::vec3>& p1, const LuaTableArg<glm::vec3>& p2)
            {
                return Line{p1, p2};
            }));
            luaAdd(cls, "points", &Line::points);
            cls.addFunction("to_ray", &Line::toRay);
            cls.addFunction("__mul", &Line::operator*);
            cls.addFunction("__tostring", &Line::toString);
        });
    }

    void LuaShape::bindBoundingBox(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            {
                auto def = luabridge::getGlobalNamespace(L).beginClass<BoundingBox::Definition>("BoundingBoxDefinition", luaClassOptions);
                def.addConstructor(luaFactory<BoundingBox::Definition>([]
                {
                    return BoundingBox::createDefinition();
                }));
                luaAdd(def, "get_entity_component", [](LuaEntityDefinition& entity)
                {
                    return entity.getComponent<BoundingBox::Definition>();
                });
                def.addFunction("__tostring", [](const BoundingBox::Definition& def)
                {
                    return BoundingBox{def}.toString();
                });
                LuaProtobufBinding{std::move(def)}
                    .convertProtobufProperty<glm::vec3, protobuf::Vec3>("min")
                    .convertProtobufProperty<glm::vec3, protobuf::Vec3>("max");
            }

            auto cls = luabridge::getGlobalNamespace(L).beginClass<BoundingBox>("BoundingBox", luaClassOptions);
            cls.addConstructor(
                luaFactory<BoundingBox>([]
            {
                return BoundingBox();
            }),
                luaFactory<BoundingBox>([](const Cube& cube)
            {
                return BoundingBox{cube};
            }),
                luaFactory<BoundingBox>([](const Sphere& sphere)
            {
                return BoundingBox{sphere};
            }),
                luaFactory<BoundingBox>([](const Capsule& capsule)
            {
                return BoundingBox{capsule};
            }),
                luaFactory<BoundingBox>([](const Polygon& poly)
            {
                return BoundingBox{poly};
            }),
                luaFactory<BoundingBox>([](const Triangle& tri)
            {
                return BoundingBox{tri};
            }),
                luaFactory<BoundingBox>([](const Frustum& frust)
            {
                return BoundingBox{frust};
            }),
                luaFactory<BoundingBox>([](const BoundingBox::Definition& def)
            {
                return BoundingBox{def};
            }),
                luaFactory<BoundingBox>([](const LuaTableArg<glm::vec3>& min, const LuaTableArg<glm::vec3>& max)
            {
                return BoundingBox{min, max};
            }));
            luaAdd(cls, "expand", [](BoundingBox& bb, const LuaTableArg<glm::vec3>& v)
            {
                return &bb.expand(v);
            }, [](BoundingBox& bb, float v)
            {
                return &bb.expand(glm::vec3(v));
            });
            luaAdd(cls, "contract", [](BoundingBox& bb, const LuaTableArg<glm::vec3>& v)
            {
                return &bb.contract(v);
            }, [](BoundingBox& bb, float v)
            {
                return &bb.contract(glm::vec3(v));
            });
            luaAdd(cls, "snap", [](BoundingBox& bb, float size)
            {
                return &bb.snap(size);
            });
            luaAdd(cls, "expand_to_position", [](BoundingBox& bb, const LuaTableArg<glm::vec3>& v)
            {
                return &bb.expandToPosition(v);
            });
            luaAdd(cls, "min", &BoundingBox::min);
            luaAdd(cls, "max", &BoundingBox::max);
            cls.addProperty("size", &BoundingBox::size);
            cls.addProperty("corners", &BoundingBox::getCorners);
            cls.addProperty("ortho", &BoundingBox::getOrtho);
            cls.addFunction("__tostring", &BoundingBox::toString);
        });
    }

    void LuaShape::bindFrustum(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<Frustum>("Frustum", luaClassOptions);
            cls.addConstructor(
                luaFactory<Frustum>([]
            {
                return Frustum();
            }),
                luaFactory<Frustum>([](const LuaTableArg<glm::mat4>& proj)
            {
                return Frustum(proj);
            }));
            cls.addFunction("__tostring", &Frustum::toString);
            cls.addFunction("__mul", &Frustum::operator*);
            cls.addProperty("center", &Frustum::getCenter);
            cls.addProperty("bounding_box", &Frustum::getBoundingBox);
            cls.addProperty("slopes", &Frustum::getSlopes);
            cls.addProperty("aligned_proj_matrix", &Frustum::getAlignedProjectionMatrix);
            cls.addFunction("get_slice", &Frustum::getSlice);
        });
    }

    void LuaShape::bindGrid(lua_State* L)
    {
        StreamUtils::tryLog([&]
        {
            auto cls = luabridge::getGlobalNamespace(L).beginClass<Grid>("Grid", luaClassOptions);
            cls.addConstructor(
                luaFactory<Grid>([]
            {
                return Grid();
            }),
                luaFactory<Grid>([](const LuaTableArg<glm::vec2>& sep)
            {
                return Grid(sep);
            }),
                luaFactory<Grid>([](const LuaTableArg<glm::vec2>& sep, const LuaTableArg<glm::uvec2>& amount)
            {
                return Grid(sep, amount);
            }),
                luaFactory<Grid>([](const LuaTableArg<glm::vec2>& sep, const LuaTableArg<glm::uvec2>& amount, const LuaTableArg<glm::vec3>& normal)
            {
                return Grid(sep, amount, normal);
            }),
                luaFactory<Grid>([](const LuaTableArg<glm::vec2>& sep, const LuaTableArg<glm::uvec2>& amount, const LuaTableArg<glm::vec3>& normal, const LuaTableArg<glm::vec3>& origin)
            {
                return Grid(sep, amount, normal, origin);
            }));
            cls.addFunction("__tostring", &Grid::toString);
            cls.addProperty("along", &Grid::getAlong);
            luaAdd(cls, "origin", &Grid::origin);
            luaAdd(cls, "normal", &Grid::normal);
            luaAdd(cls, "separation", &Grid::separation);
            luaAdd(cls, "amount", &Grid::amount);
        });
    }
} // namespace darmok
