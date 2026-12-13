#include "lua/glm.hpp"
#include "lua/protobuf.hpp"
#include "lua/scene_serialize.hpp"
#include "lua/shape.hpp"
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
    void LuaShape::bindRay(sol::state_view& lua)
    {
        StreamUtils::tryLog([&]
                            { lua.new_usertype<Ray>("Ray", sol::factories([]
                                                                          { return Ray{}; }, [](const LuaTableArg<glm::vec3>& origin, const LuaTableArg<glm::vec3>& dir)
                                                                          { return Ray{origin, dir}; }),
                                                    "from_positions", [](const LuaTableArg<glm::vec3>& vsrc, const LuaTableArg<glm::vec3>& vdst)
                                                    {
				auto const src = vsrc.value;
				auto const dst = vdst.value;
				return Ray{ src, dst - src }; }, "direction", &Ray::direction, "origin", &Ray::origin, sol::meta_function::multiplication, sol::overload(sol::resolve<glm::vec3(float) const>(&Ray::operator*), sol::resolve<Ray(const glm::mat4&) const>(&Ray::operator*)), "unproject", &Ray::unproject, "intersect", sol::overload(sol::resolve<std::optional<float>(const Plane&) const>(&Ray::intersect), sol::resolve<std::optional<float>(const Sphere&) const>(&Ray::intersect)), "intersect_normal", &Ray::intersectNormal, "reverse", &Ray::reverse, "to_line", &Ray::toLine, sol::meta_function::to_string, &Ray::toString); });
    }

    void LuaShape::bindLine(sol::state_view& lua)
    {
        StreamUtils::tryLog([&]
                            { lua.new_usertype<Line>("Line",
                                                     sol::factories(
                                                         []
                                                         { return Line{}; },
                                                         [](const Line::Points& points)
                                                         { return Line{points}; },
                                                         [](const LuaTableArg<glm::vec3>& p1, const LuaTableArg<glm::vec3>& p2)
                                                         {
                                                             return Line{p1, p2};
                                                         }),
                                                     "points", &Line::points,
                                                     "to_ray", &Line::toRay,
                                                     sol::meta_function::multiplication, &Line::operator*,
                                                     sol::meta_function::to_string, &Line::toString); });
    }

    void LuaShape::bindBoundingBox(sol::state_view& lua)
    {
        StreamUtils::tryLog([&]
                            {
        auto def = lua.new_usertype<BoundingBox::Definition>("BoundingBoxDefinition", sol::factories([]
                                                                                                     { return BoundingBox::createDefinition(); }),
                                                             "get_entity_component", [](LuaEntityDefinition& entity)
                                                             { return entity.getComponent<BoundingBox::Definition>(); }, sol::meta_function::to_string, [](const BoundingBox::Definition& def)
                                                             { return BoundingBox{def}.toString(); });
        LuaProtobufBinding{std::move(def)}
            .convertProtobufProperty<glm::vec3, protobuf::Vec3>("min")
            .convertProtobufProperty<glm::vec3, protobuf::Vec3>("max");

        lua.new_usertype<BoundingBox>("BoundingBox",
                                      sol::factories(
                                          []
                                          { return BoundingBox(); },
                                          [](const Cube& cube)
                                          { return BoundingBox{cube}; },
                                          [](const Sphere& sphere)
                                          { return BoundingBox{sphere}; },
                                          [](const Capsule& capsule)
                                          { return BoundingBox{capsule}; },
                                          [](const Polygon& poly)
                                          { return BoundingBox{poly}; },
                                          [](const Triangle& tri)
                                          { return BoundingBox{tri}; },
                                          [](const Frustum& frust)
                                          { return BoundingBox{frust}; },
                                          [](const BoundingBox::Definition& def)
                                          { return BoundingBox{def}; },
                                          [](const LuaTableArg<glm::vec3>& min, const LuaTableArg<glm::vec3>& max)
                                          {
                                              return BoundingBox{min, max};
                                          }),
                                      "expand", sol::overload([](BoundingBox& bb, const LuaTableArg<glm::vec3>& v)
                                                              { return bb.expand(v); }, [](BoundingBox& bb, float v)
                                                              { return bb.expand(glm::vec3(v)); }),
                                      "contract", sol::overload([](BoundingBox& bb, const LuaTableArg<glm::vec3>& v)
                                                                { return bb.contract(v); }, [](BoundingBox& bb, float v)
                                                                { return bb.contract(glm::vec3(v)); }),
                                      "snap", &BoundingBox::snap,
                                      "expand_to_position", sol::overload([](BoundingBox& bb, const LuaTableArg<glm::vec3>& v)
                                                                          { return bb.expandToPosition(v); }),
                                      "min", &BoundingBox::min,
                                      "max", &BoundingBox::max,
                                      "size", sol::property(&BoundingBox::size),
                                      "corners", sol::property(&BoundingBox::getCorners),
                                      "ortho", sol::property(&BoundingBox::getOrtho),
                                      sol::meta_function::to_string, &BoundingBox::toString); });
    }

    void LuaShape::bindFrustum(sol::state_view& lua)
    {
        StreamUtils::tryLog([&]
                            { lua.new_usertype<Frustum>("Frustum",
                                                        sol::factories(
                                                            []
                                                            { return Frustum(); },
                                                            [](const LuaTableArg<glm::mat4>& proj)
                                                            {
                                                                return Frustum(proj);
                                                            }),
                                                        sol::meta_function::to_string, &Frustum::toString,
                                                        sol::meta_function::multiplication, &Frustum::operator*,
                                                        "center", sol::property(&Frustum::getCenter),
                                                        "bounding_box", sol::property(&Frustum::getBoundingBox),
                                                        "slopes", sol::property(&Frustum::getSlopes),
                                                        "aligned_proj_matrix", sol::property(&Frustum::getAlignedProjectionMatrix),
                                                        "get_slice", &Frustum::getSlice); });
    }

    void LuaShape::bindGrid(sol::state_view& lua)
    {
        StreamUtils::tryLog([&]
                            { lua.new_usertype<Grid>("Grid",
                                                     sol::factories(
                                                         []
                                                         { return Grid(); },
                                                         [](const LuaTableArg<glm::vec2>& sep)
                                                         {
                                                             return Grid(sep);
                                                         },
                                                         [](const LuaTableArg<glm::vec2>& sep, const LuaTableArg<glm::uvec2>& amount)
                                                         {
                                                             return Grid(sep, amount);
                                                         },
                                                         [](const LuaTableArg<glm::vec2>& sep, const LuaTableArg<glm::uvec2>& amount, const LuaTableArg<glm::vec3>& normal)
                                                         {
                                                             return Grid(sep, amount, normal);
                                                         },
                                                         [](const LuaTableArg<glm::vec2>& sep, const LuaTableArg<glm::uvec2>& amount, const LuaTableArg<glm::vec3>& normal, const LuaTableArg<glm::vec3>& origin)
                                                         {
                                                             return Grid(sep, amount, normal, origin);
                                                         }),
                                                     sol::meta_function::to_string, &Grid::toString,
                                                     "along", sol::property(&Grid::getAlong),
                                                     "origin", &Grid::origin,
                                                     "normal", &Grid::normal,
                                                     "separation", &Grid::separation,
                                                     "amount", &Grid::amount); });
    }
} // namespace darmok