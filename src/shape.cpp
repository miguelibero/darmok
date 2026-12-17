#include <darmok/glm_serialize.hpp>
#include <darmok/math.hpp>
#include <darmok/shape.hpp>
#include <darmok/string.hpp>
#include <ranges>

#include <cmath>

#include <array>
#include <bgfx/bgfx.h>
#include <bx/bx.h>
#include <darmok/convert.hpp>
#include <darmok/protobuf/mesh.pb.h>
#include <darmok/utils.hpp>
#include <darmok/viewport.hpp>
#include <format>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_projection.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_uint2.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/intersect.hpp>
#include <glm/gtx/matrix_operation.hpp>
#include <glm/gtx/norm.hpp>
#include <glm/gtx/string_cast.hpp>
#include <glm/matrix.hpp>
#include <limits>
#include <math.h>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace darmok
{
    const Rectangle& Rectangle::standard() noexcept
    {
        const static Rectangle v;
        return v;
    }

    Rectangle::Rectangle(const glm::vec2& size, const glm::vec2& origin) noexcept
        : size{size}, origin{origin}
    {
    }

    Rectangle::Rectangle(const Definition& def) noexcept
        : size{convert<glm::vec2>(def.size())}, origin{convert<glm::vec2>(def.origin())}
    {
    }

    Rectangle::operator Definition() const noexcept
    {
        Definition def;
        *def.mutable_size() = convert<protobuf::Vec2>(size);
        *def.mutable_origin() = convert<protobuf::Vec2>(origin);
        return def;
    }

    Rectangle::Definition Rectangle::createDefinition()
    {
        return standard();
    }

    std::string Rectangle::toString() const noexcept
    {
        return StringUtils::format("Rectangle(size={}, origin={})", size, origin);
    }

    std::vector<Line> Rectangle::toLines() const noexcept
    {
        glm::vec3 const v0{origin - (size * 0.5F), 0};
        auto const v1 = v0 + glm::vec3{size.x, 0, 0};
        auto const v2 = v0 + glm::vec3{size.x, size.y, 0};
        auto const v3 = v0 + glm::vec3{0, size.y, 0};
        return {Line{v0, v1}, Line{v1, v2}, Line{v2, v3}, Line{v3, v0}};
    }

    BoundingBox Rectangle::getBoundingBox() const noexcept
    {
        glm::vec3 const v0{origin - (size * 0.5F), 0};
        auto const v2 = v0 + glm::vec3{size.x, size.y, 0};
        return BoundingBox{v0, v2};
    }

    Rectangle& Rectangle::operator*=(float scale) noexcept
    {
        size *= scale;
        origin *= scale;
        return *this;
    }

    Rectangle Rectangle::operator*(float scale) const noexcept
    {
        Rectangle copy{*this};
        copy *= scale;
        return copy;
    }

    Circle::Circle(const glm::vec2& origin, float radius) noexcept
        : radius{radius}, origin{origin}
    {
    }

    Circle::Circle(float radius, const glm::vec2& origin) noexcept
        : radius{radius}, origin{origin}
    {
    }

    Circle::Circle(const Definition& def) noexcept
        : radius{def.radius()}, origin{convert<glm::vec2>(def.origin())}
    {
    }

    Circle::operator Definition() const noexcept
    {
        Definition def;
        def.set_radius(radius);
        *def.mutable_origin() = convert<protobuf::Vec2>(origin);
        return def;
    }

    std::string Circle::toString() const noexcept
    {
        return StringUtils::format("Circle(radius={}, origin={})", radius, origin);
    }

    const Circle& Circle::standard() noexcept
    {
        static const Circle v;
        return v;
    }

    Circle& Circle::operator*=(float scale) noexcept
    {
        radius *= scale;
        origin *= scale;
        return *this;
    }

    Circle Circle::operator*(float scale) const noexcept
    {
        Circle copy{*this};
        copy *= scale;
        return copy;
    }

    Cube::Cube(const glm::vec3& size, const glm::vec3& origin) noexcept
        : size{size}, origin{origin}
    {
    }

    Cube::Cube(const BoundingBox& bbox) noexcept
        : size{bbox.max - bbox.min}, origin{bbox.min + (size * 0.5F)}
    {
    }

    Cube::Cube(const Definition& def) noexcept
        : size{convert<glm::vec3>(def.size())}, origin{convert<glm::vec3>(def.origin())}
    {
    }

    Cube::operator Definition() const noexcept
    {
        Definition def;
        *def.mutable_size() = convert<protobuf::Vec3>(size);
        *def.mutable_origin() = convert<protobuf::Vec3>(origin);
        return def;
    }

    const Cube& Cube::standard() noexcept
    {
        const static Cube v;
        return v;
    }

    bool Cube::empty() const noexcept
    {
        return glm::length2(size) == 0.F;
    }

    Cube::Definition Cube::createDefinition()
    {
        return standard();
    }

    std::string Cube::toString() const noexcept
    {
        return StringUtils::format("Cube(size={}, origin={})", size, origin);
    }

    BoundingBox Cube::getBoundingBox() const noexcept
    {
        return BoundingBox{origin - size * 0.5F, origin + size * 0.5F};
    }

    Cube& Cube::operator*=(float scale) noexcept
    {
        size *= scale;
        origin *= scale;
        return *this;
    }

    Cube Cube::operator*(float scale) const noexcept
    {
        Cube cube{*this};
        cube *= scale;
        return cube;
    }

    Triangle::Triangle(const glm::vec3& vert1, const glm::vec3& vert2, const glm::vec3& vert3) noexcept
        : vertices{vert1, vert2, vert3}
    {
    }

    Triangle::Triangle(const Vertices& vertices) noexcept
        : vertices{vertices}
    {
    }

    Triangle::Triangle(const Definition& def) noexcept
        : vertices{
              convert<glm::vec3>(def.vertex1()),
              convert<glm::vec3>(def.vertex2()),
              convert<glm::vec3>(def.vertex3()),
          }
    {
    }

    Triangle::operator Definition() const noexcept
    {
        Definition def;
        *def.mutable_vertex1() = convert<protobuf::Vec3>(vertices[0]);
        *def.mutable_vertex2() = convert<protobuf::Vec3>(vertices[1]);
        *def.mutable_vertex3() = convert<protobuf::Vec3>(vertices[2]);
        return def;
    }

    std::string Triangle::toString() const noexcept
    {
        return StringUtils::format("Triangle({}, {}, {})", vertices[0], vertices[1], vertices[2]);
    }

    glm::vec3 Triangle::getNormal() const
    {
        auto const edge1 = vertices[1] - vertices[0];
        auto const edge2 = vertices[2] - vertices[0];
        auto const normal = glm::cross(edge1, edge2);
        return normal;
    }

    glm::vec3 Triangle::getTangent(const TextureTriangle& texTri) const noexcept
    {
        glm::vec3 const edge1 = vertices[1] - vertices[0];
        glm::vec3 const edge2 = vertices[2] - vertices[0];
        glm::vec2 const deltaUV1 = texTri.coordinates[1] - texTri.coordinates[0];
        glm::vec2 const deltaUV2 = texTri.coordinates[2] - texTri.coordinates[0];

        glm::vec3 tangent = edge1;
        float const r = (deltaUV1.x * deltaUV2.y) - (deltaUV2.x * deltaUV1.y);
        if(r != 0.0F)
        {
            tangent.x = ((deltaUV2.y * edge1.x) - (deltaUV1.y * edge2.x)) / r;
            tangent.y = ((deltaUV2.y * edge1.y) - (deltaUV1.y * edge2.y)) / r;
            tangent.z = ((deltaUV2.y * edge1.z) - (deltaUV1.y * edge2.z)) / r;
        }
        tangent = glm::normalize(tangent);
        return tangent;
    }

    glm::vec3 Triangle::getTangent(const TextureTriangle& texTri, const glm::vec3& normal) const noexcept
    {
        auto tangent = getTangent(texTri);
        auto const d = glm::dot(normal, tangent);
        if(!std::isnan(d))
        {
            tangent = glm::normalize(tangent - normal * d);
        }
        return tangent;
    }

    Triangle& Triangle::operator*=(float scale) noexcept
    {
        for(auto& vert : vertices)
        {
            vert *= scale;
        }
        return *this;
    }

    Triangle Triangle::operator*(float scale) const noexcept
    {
        Triangle tri = *this;
        tri *= scale;
        return tri;
    }

    TextureTriangle::TextureTriangle(const glm::vec2& coord1, const glm::vec2& coord2, const glm::vec2& coord3) noexcept
        : coordinates{coord1, coord2, coord3}
    {
    }

    TextureTriangle::TextureTriangle(const Coordinates& coordinates) noexcept
        : coordinates{coordinates}
    {
    }

    std::string TextureTriangle::toString() const noexcept
    {
        return StringUtils::format("TextureTriangle({}, {}, {})", coordinates[0], coordinates[1], coordinates[2]);
    }

    TextureTriangle& TextureTriangle::operator*=(float scale) noexcept
    {
        for(auto& coord : coordinates)
        {
            coord *= scale;
        }
        return *this;
    }

    TextureTriangle TextureTriangle::operator*(float scale) const noexcept
    {
        TextureTriangle tri = *this;
        tri *= scale;
        return tri;
    }

    Polygon::Polygon(Triangles tris, const glm::vec3& origin) noexcept
        : triangles{std::move(tris)}, origin{origin}
    {
    }

    Polygon::Polygon(const Definition& def) noexcept
        : triangles{std::ranges::to<decltype(triangles)>(def.triangles())}, origin{convert<glm::vec3>(def.origin())}
    {
    }

    Polygon::Polygon(const protobuf::Mesh& /*meshDef*/) noexcept
    {
    }

    Polygon::Definition Polygon::createDefinition() noexcept
    {
        return {};
    }

    Polygon::operator Definition() const noexcept
    {
        Definition def;
        for(const auto& tri : triangles)
        {
            *def.add_triangles() = static_cast<protobuf::Triangle>(tri);
        }
        *def.mutable_origin() = convert<protobuf::Vec3>(origin);
        return def;
    }

    std::string Polygon::toString() const noexcept
    {
        return StringUtils::format("Polygon({}, origin={})", StringUtils::join(", ", triangles), origin);
    }

    Polygon& Polygon::operator*=(float scale) noexcept
    {
        for(auto& tri : triangles)
        {
            tri *= scale;
        }
        return *this;
    }

    Polygon Polygon::operator*(float scale) const noexcept
    {
        Polygon poly = *this;
        poly *= scale;
        return poly;
    }

    const Sphere& Sphere::standard() noexcept
    {
        const static Sphere v;
        return v;
    }

    Sphere::Definition Sphere::createDefinition() noexcept
    {
        return standard();
    }

    Sphere::Sphere(const glm::vec3& origin, float radius) noexcept
        : radius{radius}, origin{origin}
    {
    }

    Sphere::Sphere(float radius, const glm::vec3& origin) noexcept
        : radius{radius}, origin{origin}
    {
    }

    Sphere::Sphere(const Definition& def) noexcept
        : radius{def.radius()}, origin{convert<glm::vec3>(def.origin())}
    {
    }

    Sphere::operator Definition() const noexcept
    {
        Definition def;
        def.set_radius(radius);
        *def.mutable_origin() = convert<protobuf::Vec3>(origin);
        return def;
    }

    std::string Sphere::toString() const noexcept
    {
        return StringUtils::format("Sphere(radius={}, origin={})", radius, origin);
    }

    Sphere& Sphere::operator*=(float scale) noexcept
    {
        origin *= scale;
        radius *= scale;
        return *this;
    }

    Sphere Sphere::operator*(float scale) const noexcept
    {
        Sphere copy(*this);
        copy *= scale;
        return copy;
    }

    BoundingBox Sphere::getBoundingBox() const noexcept
    {
        return BoundingBox{origin - glm::vec3{radius}, origin + glm::vec3{radius}};
    }

    Plane::Plane(const glm::vec3& normal, float distance) noexcept
        : normal(normal), distance(distance)
    {
    }

    Plane::Plane(const Triangle& tri) noexcept
        : normal{glm::normalize(tri.getNormal())}, distance{glm::dot(normal, tri.vertices[0])}
    {
    }

    Plane::Plane(const Definition& def) noexcept
        : normal{convert<glm::vec3>(def.normal())}, distance{def.distance()}
    {
    }

    Plane::operator Definition() const noexcept
    {
        Definition def;
        *def.mutable_normal() = convert<protobuf::Vec3>(normal);
        def.set_distance(distance);
        return def;
    }

    bool Plane::contains(const glm::vec3& point) const noexcept
    {
        constexpr float eps = 1e-5F;
        return glm::abs(signedDistanceTo(point)) < eps;
    }

    float Plane::signedDistanceTo(const glm::vec3& point) const noexcept
    {
        return glm::dot(glm::normalize(normal), point) - distance;
    }

    bool Plane::isInFront(const glm::vec3& point) const noexcept
    {
        return signedDistanceTo(point) > 0;
    }

    bool Plane::isInFront(const BoundingBox& bbox) const noexcept
    {
        for(auto const& corner : bbox.getCorners())
        {
            if(signedDistanceTo(corner) <= 0.F)
            {
                return false;
            }
        }
        return true;
    }

    bool Plane::isInFront(const Sphere& sphere) const noexcept
    {
        return signedDistanceTo(sphere.origin) > sphere.radius;
    }

    const Plane& Plane::standard() noexcept
    {
        const static Plane v;
        return v;
    }

    glm::vec3 Plane::getOrigin() const noexcept
    {
        auto const len = glm::length(normal);
        return normal * distance / (len * len);
    }

    glm::vec3 Plane::getAlong() const noexcept
    {
        return Math::getAlongNormal(normal);
    }

    glm::mat4 Plane::getTransform(const glm::vec3& up) const noexcept
    {
        auto mtx = glm::mat4(1);
        mtx = glm::translate(mtx, getOrigin());
        mtx *= glm::mat4_cast(Math::quatLookAt(-normal, up));
        return mtx;
    }

    std::string Plane::toString() const noexcept
    {
        return StringUtils::format("Plane(normal={}, distance={})", normal, distance);
    }

    Line Plane::getNormalLine() const noexcept
    {
        auto const origin = getOrigin();
        return Line(origin, origin + normal);
    }

    glm::vec2 Plane::getLocalCoordinates(const glm::vec3& pos) const noexcept
    {
        auto const relPos = pos - getOrigin();
        auto const u = getAlong();
        auto const v = glm::cross(u, normal);
        return {glm::dot(u, relPos), glm::dot(v, relPos)};
    }

    Plane Plane::operator*(const glm::mat4& transform) const noexcept
    {
        Plane copy(*this);
        copy *= transform;
        return copy;
    }

    Plane& Plane::operator*=(const glm::mat4& transform) noexcept
    {
        auto origin = getOrigin();
        auto const torigin = transform * glm::vec4(origin, 1.F);
        origin = torigin / torigin.w;

        normal = transform * glm::vec4(normal, 0.F);
        distance = glm::dot(normal, origin);

        return *this;
    }

    Ray::Ray(const glm::vec3& origin, const glm::vec3& dir) noexcept
        : origin(origin), direction(dir)
    {
    }

    Ray::Ray(const Line& line) noexcept
        : origin(line.points[0]), direction(line.points[1] - line.points[0])
    {
    }

    Ray Ray::operator*(const glm::mat4& transform) const noexcept
    {
        Ray copy(*this);
        copy *= transform;
        return copy;
    }

    Ray& Ray::operator*=(const glm::mat4& transform) noexcept
    {
        direction = transform * glm::vec4(direction, 0);
        origin = transform * glm::vec4(origin, 1);
        return *this;
    }

    std::string Ray::toString() const noexcept
    {
        return StringUtils::format("Ray(origin={}, direction={})", origin, direction);
    }

    Line Ray::toLine() const noexcept
    {
        return Line(origin, origin + direction);
    }

    Ray& Ray::reverse() noexcept
    {
        origin = origin + direction;
        direction *= -1.F;
        return *this;
    }

    std::optional<float> Ray::intersect(const Plane& plane) const noexcept
    {
        float dist = NAN;
        if(glm::intersectRayPlane(origin, direction, plane.getOrigin(), plane.normal, dist))
        {
            return dist;
        }
        return std::nullopt;
    }

    std::optional<float> Ray::intersect(const Sphere& sphere) const noexcept
    {
        float dist = NAN;
        if(glm::intersectRaySphere(origin, glm::normalize(direction), sphere.origin, sphere.radius * sphere.radius, dist))
        {
            return dist;
        }
        return std::nullopt;
    }

    std::optional<float> Ray::intersect(
        const BoundingBox& bounds) const noexcept
    {
        float tEnter = 0.F;
        float tExit = std::numeric_limits<float>::max();

        for(int i = 0; i < 3; ++i)
        {
            const float orig = origin[i];
            const float dir = direction[i];

            if(glm::abs(dir) < 1e-7F)
            {
                if(orig < bounds.min[i] || orig > bounds.max[i])
                {
                    return std::nullopt;
                }
                continue;
            }

            const float invDir = 1.F / dir;

            float t1 = (bounds.min[i] - orig) * invDir;
            float t2 = (bounds.max[i] - orig) * invDir;

            if(t1 > t2)
            {
                std::swap(t1, t2);
            }

            tEnter = glm::max(tEnter, t1);
            tExit = glm::min(tExit, t2);

            if(tEnter > tExit)
            {
                return std::nullopt;
            }
        }

        if(tExit < 0.F)
        {
            return std::nullopt;
        }

        return tEnter > 0.F ? tEnter : tExit;
    }

    std::optional<NormalIntersection> Ray::intersectNormal(const Sphere& sphere) const noexcept
    {
        NormalIntersection intersect;
        if(glm::intersectRaySphere(origin, glm::normalize(direction), sphere.origin, sphere.radius, intersect.position, intersect.normal))
        {
            return intersect;
        }
        return std::nullopt;
    }

    std::optional<DistanceIntersection> Ray::intersect(const Triangle& tri) const noexcept
    {
        DistanceIntersection intersect;
        if(glm::intersectRayTriangle(origin, direction, tri.vertices[0], tri.vertices[1], tri.vertices[2], intersect.position, intersect.distance))
        {
            return intersect;
        }
        return std::nullopt;
    }

    Ray Ray::unproject(const glm::vec2& screenPosition, const glm::mat4& model, const glm::mat4& proj, const Viewport& viewport) noexcept
    {
        auto const near = glm::unProject(glm::vec3(screenPosition, 0), model, proj, viewport.getValues());
        auto const far = glm::unProject(glm::vec3(screenPosition, 1), model, proj, viewport.getValues());

        return Ray(near, glm::normalize(far - near));
    }

    glm::vec3 Ray::operator*(float dist) const noexcept
    {
        return origin + (direction * dist);
    }

    Line::Line(const glm::vec3& point1, const glm::vec3& point2) noexcept
        : points{point1, point2}
    {
    }

    Line::Line(const Points& points) noexcept
        : points(points)
    {
    }

    Line::Line(const Ray& ray) noexcept
        : points{ray.origin, ray.origin + ray.direction}
    {
    }

    std::string Line::toString() const noexcept
    {
        return StringUtils::format("Line({}, {})", points[0], points[1]);
    }

    Ray Line::toRay() const noexcept
    {
        return Ray(*this);
    }

    float Line::getLength() const noexcept
    {
        return glm::distance(points[1], points[0]);
    }

    glm::vec3 Line::operator*(float dist) const noexcept
    {
        return points[0] + ((points[1] - points[0]) * dist);
    }

    std::optional<std::array<NormalIntersection, 2>> Line::intersect(const Sphere& sphere) const noexcept
    {
        std::array<NormalIntersection, 2> intersect;
        if(glm::intersectLineSphere(points[0], points[1], sphere.origin, sphere.radius,
                                    intersect[0].position, intersect[0].normal, intersect[1].position, intersect[1].normal))
        {
            return intersect;
        }
        return std::nullopt;
    }

    std::string NormalIntersection::toString() const noexcept
    {
        return StringUtils::format("NormalIntersection(position={}, normal={})", position, normal);
    }

    std::string DistanceIntersection::toString() const noexcept
    {
        return StringUtils::format("DistanceIntersection(position={}, distance={})", position, distance);
    }

    std::optional<glm::vec3> Line::intersect(const Triangle& tri) const noexcept
    {
        glm::vec3 pos;
        if(glm::intersectLineTriangle(points[0], points[1], tri.vertices[0], tri.vertices[1], tri.vertices[2], pos))
        {
            return pos;
        }
        return std::nullopt;
    }

    glm::vec3 Line::closestPoint(const glm::vec3& p) const noexcept
    {
        return glm::closestPointOnLine(p, points[0], points[1]);
    }

    glm::mat4 Line::getTransform(const glm::vec3& up) const noexcept
    {
        auto const diff = points[1] - points[0];
        auto const len = glm::length(diff);
        auto mtx = glm::translate(glm::mat4{1.F}, points[0]);
        if(len > 0.F)
        {
            mtx *= glm::mat4_cast(Math::quatLookAt(diff / len, up));
            mtx = glm::scale(mtx, glm::vec3{len});
        }
        return mtx;
    }

    Grid::Grid(const glm::vec2& separation, const glm::uvec2& amount, const glm::vec3& normal, const glm::vec3& origin) noexcept
        : separation(separation), amount(amount), normal(normal), origin(origin)
    {
    }

    std::string Grid::toString() const noexcept
    {
        return StringUtils::format("Grid(separation={}, amount={}, normal={}, origin={})",
                                   separation, amount, normal, origin);
    }

    glm::vec3 Grid::getAlong() const noexcept
    {
        return Math::getAlongNormal(normal);
    }

    Capsule::Capsule(float cylinderHeight, float radius, const glm::vec3& origin) noexcept
        : cylinderHeight{cylinderHeight}, radius{radius}, origin{origin}
    {
    }

    Capsule::Capsule(const Definition& def) noexcept
        : cylinderHeight{def.cylinder_height()}, radius{def.radius()}, origin{convert<glm::vec3>(def.origin())}
    {
    }

    Capsule::operator Definition() const noexcept
    {
        Definition def;
        def.set_cylinder_height(cylinderHeight);
        def.set_radius(radius);
        *def.mutable_origin() = convert<protobuf::Vec3>(origin);
        return def;
    }

    std::string Capsule::toString() const noexcept
    {
        return StringUtils::format("Capsule(cylinderHeight={}, radius={}, origin={})",
                                   cylinderHeight, radius, origin);
    }

    Capsule::Definition Capsule::createDefinition() noexcept
    {
        return standard();
    }

    const Capsule& Capsule::standard() noexcept
    {
        const static Capsule v;
        return v;
    }

    BoundingBox Capsule::getBoundingBox() const noexcept
    {
        return BoundingBox{origin - glm::vec3{radius, cylinderHeight, radius}, origin + glm::vec3{radius, cylinderHeight, radius}};
    }

    Capsule& Capsule::operator*=(float scale) noexcept
    {
        cylinderHeight *= scale;
        radius *= scale;
        origin *= scale;
        return *this;
    }

    Capsule Capsule::operator*(float scale) const noexcept
    {
        Capsule copy{*this};
        copy *= scale;
        return copy;
    }

    Cylinder::Definition Cylinder::createDefinition() noexcept
    {
        return standard();
    }

    Cylinder::Cylinder(float height, float radius, const glm::vec3& origin) noexcept
        : height{height}, radius{radius}, origin{origin}
    {
    }

    Cylinder::Cylinder(const Definition& def) noexcept
        : height{def.height()}, radius{def.radius()}, origin{convert<glm::vec3>(def.origin())}
    {
    }

    Cylinder::operator Definition() const noexcept
    {
        Definition def;
        def.set_height(height);
        def.set_radius(radius);
        *def.mutable_origin() = convert<protobuf::Vec3>(origin);
        return def;
    }

    std::string Cylinder::toString() const noexcept
    {
        return StringUtils::format("Cylinder(height={}, radius={}, origin={})", height, radius, origin);
    }

    const Cylinder& Cylinder::standard() noexcept
    {
        static const Cylinder v;
        return v;
    }

    BoundingBox Cylinder::getBoundingBox() const noexcept
    {
        return BoundingBox{origin - glm::vec3{radius, height, radius}, origin + glm::vec3{radius, height, radius}};
    }

    Cylinder& Cylinder::operator*=(float scale) noexcept
    {
        height *= scale;
        radius *= scale;
        origin *= scale;
        return *this;
    }

    Cylinder Cylinder::operator*(float scale) const noexcept
    {
        Cylinder copy{*this};
        copy *= scale;
        return copy;
    }

    Cone::Definition Cone::createDefinition() noexcept
    {
        return standard();
    }

    Cone::Cone(float height, float radius, const glm::vec3& origin) noexcept
        : height{height}, radius{radius}, origin{origin}
    {
    }

    Cone::Cone(const Definition& def) noexcept
        : height{def.height()}, radius{def.radius()}, origin{convert<glm::vec3>(def.origin())}
    {
    }

    Cone::operator Definition() const noexcept
    {
        Definition def;
        def.set_height(height);
        def.set_radius(radius);
        *def.mutable_origin() = convert<protobuf::Vec3>(origin);
        return def;
    }

    std::string Cone::toString() const noexcept
    {
        return StringUtils::format("Cone(height={}, radius={}, origin={})", height, radius, origin);
    }

    const Cone& Cone::standard() noexcept
    {
        static const Cone v;
        return v;
    }

    BoundingBox Cone::getBoundingBox() const noexcept
    {
        return BoundingBox{origin - glm::vec3{radius, 0, radius}, origin + glm::vec3{radius, height, radius}};
    }

    Cone& Cone::operator*=(float scale) noexcept
    {
        height *= scale;
        radius *= scale;
        origin *= scale;
        return *this;
    }

    Cone Cone::operator*(float scale) const noexcept
    {
        Cone copy{*this};
        copy *= scale;
        return copy;
    }

    BoundingBox::Definition BoundingBox::createDefinition() noexcept
    {
        return {};
    }

    BoundingBox::BoundingBox() noexcept
        : min{0}, max{0}
    {
    }

    BoundingBox::BoundingBox(const glm::vec3& min, const glm::vec3& max) noexcept
        : min{min}, max{max}
    {
    }

    BoundingBox::BoundingBox(const Cube& cube) noexcept
    {
        auto const half = cube.size * 0.5F;
        min = cube.origin - half;
        max = cube.origin + half;
    }

    BoundingBox::BoundingBox(const Sphere& sphere) noexcept
    {
        auto const half = glm::vec3(sphere.radius);
        min = sphere.origin - half;
        max = sphere.origin + half;
    }

    BoundingBox::BoundingBox(const Capsule& capsule) noexcept
    {
        auto half = glm::vec3(capsule.radius);
        half.y += capsule.cylinderHeight * 0.5F;
        min = capsule.origin - half;
        max = capsule.origin + half;
    }

    BoundingBox::BoundingBox(const Polygon& poly) noexcept
        : min{bx::kFloatInfinity}, max{-bx::kFloatInfinity}
    {
        if(poly.triangles.empty())
        {
            max = min = glm::vec3(0.F);
        }
        else
        {
            for(const auto& tri : poly.triangles)
            {
                operator+=(tri);
            }
            operator+=(poly.origin);
        }
    }

    BoundingBox::BoundingBox(const Triangle& tri) noexcept
        : min{bx::kFloatInfinity}, max{-bx::kFloatInfinity}
    {
        for(const auto& v : tri.vertices)
        {
            expandToPosition(v);
        }
    }

    BoundingBox::BoundingBox(const Frustum& frust) noexcept
        : min{bx::kFloatInfinity}, max{-bx::kFloatInfinity}
    {
        for(const auto& corner : frust.corners)
        {
            expandToPosition(corner);
        }
    }

    BoundingBox::BoundingBox(const Definition& def) noexcept
        : min{convert<glm::vec3>(def.min())}, max{convert<glm::vec3>(def.max())}
    {
    }

    BoundingBox::operator Definition() const noexcept
    {
        Definition def;
        *def.mutable_min() = convert<protobuf::Vec3>(min);
        *def.mutable_max() = convert<protobuf::Vec3>(max);
        return def;
    }

    [[nodiscard]] BoundingBox BoundingBox::everything() noexcept
    {
        return BoundingBox{glm::vec3{-bx::kFloatInfinity}, glm::vec3{bx::kFloatInfinity}};
    }

    BoundingBox& BoundingBox::operator+=(const BoundingBox& bb) noexcept
    {
        min = glm::min(min, bb.min);
        max = glm::max(max, bb.max);
        return *this;
    }

    BoundingBox BoundingBox::operator+(const BoundingBox& bb) const noexcept
    {
        BoundingBox sum = *this;
        sum += bb;
        return sum;
    }

    BoundingBox& BoundingBox::operator+=(const glm::vec3& v) noexcept
    {
        min += v;
        max += v;
        return *this;
    }

    BoundingBox BoundingBox::operator+(const glm::vec3& v) const noexcept
    {
        BoundingBox r = *this;
        r += v;
        return r;
    }

    BoundingBox& BoundingBox::operator-=(const glm::vec3& v) noexcept
    {
        min -= v;
        max -= v;
        return *this;
    }

    BoundingBox BoundingBox::operator-(const glm::vec3& v) const noexcept
    {
        BoundingBox r = *this;
        r -= v;
        return r;
    }

    BoundingBox BoundingBox::operator*(const glm::mat4& trans) const noexcept
    {
        BoundingBox r(*this);
        r *= trans;
        return r;
    }

    BoundingBox& BoundingBox::operator+=(const Triangle& tri) noexcept
    {
        for(const auto& v : tri.vertices)
        {
            expandToPosition(v);
        }
        return *this;
    }

    BoundingBox BoundingBox::operator+(const Triangle& tri) const noexcept
    {
        BoundingBox r(*this);
        r += tri;
        return r;
    }

    std::array<glm::vec3, 8> BoundingBox::getCorners() const noexcept
    {
        return {
            glm::vec3(min.x, min.y, min.z),
            glm::vec3(min.x, max.y, min.z),
            glm::vec3(min.x, min.y, max.z),
            glm::vec3(min.x, max.y, max.z),
            glm::vec3(max.x, min.y, min.z),
            glm::vec3(max.x, max.y, min.z),
            glm::vec3(max.x, min.y, max.z),
            glm::vec3(max.x, max.y, max.z),
        };
    }

    glm::vec3 BoundingBox::getCenter() const noexcept
    {
        return min + (size() * 0.5F);
    }

    BoundingBox& BoundingBox::operator*=(const glm::mat4& trans) noexcept
    {
        auto corners = getCorners();

        min = glm::vec3(bx::kFloatInfinity);
        max = glm::vec3(-bx::kFloatInfinity);

        for(auto& corner : corners)
        {
            corner = trans * glm::vec4(corner, 1.0F);
            expandToPosition(corner);
        }

        return *this;
    }

    BoundingBox& BoundingBox::expand(const glm::vec3& size) noexcept
    {
        min -= size;
        max += size;
        return *this;
    }

    BoundingBox& BoundingBox::contract(const glm::vec3& size) noexcept
    {
        min += size;
        max -= size;
        return *this;
    }

    BoundingBox& BoundingBox::snap(const float snapSize) noexcept
    {
        auto const f = (max - min) / snapSize;
        min = glm::floor(min / f) * f;
        max = glm::ceil(max / f) * f;
        return *this;
    }

    BoundingBox& BoundingBox::expandToPosition(const glm::vec3& pos) noexcept
    {
        min = glm::min(min, pos);
        max = glm::max(max, pos);
        return *this;
    }

    bool BoundingBox::contains(const glm::vec3& position) const noexcept
    {
        return glm::all(glm::greaterThanEqual(position, min)) && glm::all(glm::lessThanEqual(position, max));
    }

    bool BoundingBox::empty() const noexcept
    {
        return glm::distance2(min, max) == 0.F;
    }

    glm::vec3 BoundingBox::size() const noexcept
    {
        return max - min;
    }

    std::string BoundingBox::toString() const noexcept
    {
        return StringUtils::format("BoundingBox(min={}, max={})", min, max);
    }

    glm::mat4 BoundingBox::getOrtho() const noexcept
    {
        return Math::ortho(min.x, max.x, min.y, max.y, min.z, max.z);
    }

    Frustum::Frustum(const glm::mat4& mtx, bool inverse) noexcept
    {
        auto const nd = Math::getNormalizedNearDepth();

        corners = {
            glm::vec3{-1, -1, nd},
            glm::vec3{1, -1, nd},
            glm::vec3{-1, 1, nd},
            glm::vec3{1, 1, nd},
            glm::vec3{-1, -1, 1},
            glm::vec3{1, -1, 1},
            glm::vec3{-1, 1, 1},
            glm::vec3{1, 1, 1},
        };

        auto const invProj = inverse ? mtx : glm::inverse(mtx);

        for(auto& corner : corners)
        {
            auto const tcorner = invProj * glm::vec4(corner, 1.0);
            corner = tcorner / tcorner.w;
        }
    }

    std::array<glm::vec3, 4> Frustum::getSlopes() const noexcept
    {
        return {
            getCorner(CornerType::FarBottomLeft) - getCorner(CornerType::NearBottomLeft),
            getCorner(CornerType::FarBottomRight) - getCorner(CornerType::NearBottomRight),
            getCorner(CornerType::FarTopLeft) - getCorner(CornerType::NearTopLeft),
            getCorner(CornerType::FarTopRight) - getCorner(CornerType::NearTopRight),
        };
    }

    Frustum Frustum::getSlice(float nearFactor, float farFactor) const noexcept
    {
        auto slopes = getSlopes();
        Frustum frust;

        const auto& botLeft = getCorner(CornerType::NearBottomLeft);
        const auto& botRight = getCorner(CornerType::NearBottomRight);
        const auto& topLeft = getCorner(CornerType::NearTopLeft);
        const auto& topRight = getCorner(CornerType::NearTopRight);

        frust.getCorner(CornerType::NearBottomLeft) = botLeft + (slopes[0] * nearFactor);
        frust.getCorner(CornerType::NearBottomRight) = botRight + (slopes[1] * nearFactor);
        frust.getCorner(CornerType::NearTopLeft) = topLeft + (slopes[2] * nearFactor);
        frust.getCorner(CornerType::NearTopRight) = topRight + (slopes[3] * nearFactor);

        frust.getCorner(CornerType::FarBottomLeft) = botLeft + (slopes[0] * farFactor);
        frust.getCorner(CornerType::FarBottomRight) = botRight + (slopes[1] * farFactor);
        frust.getCorner(CornerType::FarTopLeft) = topLeft + (slopes[2] * farFactor);
        frust.getCorner(CornerType::FarTopRight) = topRight + (slopes[3] * farFactor);

        return frust;
    }

    glm::mat4 Frustum::getAlignedProjectionMatrix() const noexcept
    {
        const auto& nbl = getCorner(CornerType::NearBottomLeft);
        const auto& nbr = getCorner(CornerType::NearBottomRight);
        const auto& ntl = getCorner(CornerType::NearTopLeft);
        const auto& fbl = getCorner(CornerType::FarBottomLeft);
        auto const left = nbl.x;
        auto const right = nbr.x;
        auto const bottom = nbl.y;
        auto const top = ntl.y;
        auto const near = nbl.z;
        auto const far = fbl.z;
        return Math::frustum(left, right, bottom, top, near, far);
    }

    bool Frustum::canSee(const BoundingBox& bbox) const noexcept
    {
        for(auto const& plane : getPlanes())
        {
            if(plane.isInFront(bbox))
            {
                return false;
            }
        }
        return true;
    }

    const glm::vec3& Frustum::getCorner(Frustum::CornerType type) const noexcept
    {
        return corners[toUnderlying(type)];
    }

    glm::vec3& Frustum::getCorner(Frustum::CornerType type) noexcept
    {
        return corners[toUnderlying(type)];
    }

    Plane Frustum::getPlane(Frustum::PlaneType type) const noexcept
    {
        auto const createPlane = [this](CornerType a, CornerType b, CornerType c)
        {
            return Plane(Triangle(getCorner(a), getCorner(b), getCorner(c)));
        };

        switch(type)
        {
        case PlaneType::Near:
            return createPlane(CornerType::NearTopRight, CornerType::NearBottomRight, CornerType::NearBottomLeft);
        case PlaneType::Far:
            return createPlane(CornerType::FarTopLeft, CornerType::FarBottomLeft, CornerType::FarBottomRight);
        case PlaneType::Bottom:
            return createPlane(CornerType::FarBottomLeft, CornerType::NearBottomLeft, CornerType::NearBottomRight);
        case PlaneType::Top:
            return createPlane(CornerType::FarTopRight, CornerType::NearTopRight, CornerType::NearTopLeft);
        case PlaneType::Left:
            return createPlane(CornerType::NearTopLeft, CornerType::NearBottomLeft, CornerType::FarBottomLeft);
        case PlaneType::Right:
            return createPlane(CornerType::FarTopRight, CornerType::FarBottomRight, CornerType::NearBottomRight);
        default:
            break;
        }
        return Plane{};
    }

    std::array<Plane, toUnderlying(Frustum::PlaneType::Count)> Frustum::getPlanes() const noexcept
    {
        return {
            getPlane(PlaneType::Near),
            getPlane(PlaneType::Far),
            getPlane(PlaneType::Bottom),
            getPlane(PlaneType::Top),
            getPlane(PlaneType::Left),
            getPlane(PlaneType::Right),
        };
    }

    BoundingBox Frustum::getBoundingBox() const noexcept
    {
        BoundingBox bb(
            glm::vec3(bx::kFloatInfinity),
            glm::vec3(-bx::kFloatInfinity));

        for(const auto& corner : corners)
        {
            bb.min = glm::min(bb.min, corner);
            bb.max = glm::max(bb.max, corner);
        }

        return bb;
    }

    glm::vec3 Frustum::getCenter() const noexcept
    {
        auto center = glm::vec3(0.0F);
        for(const auto& corner : corners)
        {
            center += corner;
        }
        return center / static_cast<float>(corners.size());
    }

    std::string Frustum::toString() const noexcept
    {
        std::string str = "Frustum(";
        auto planes = getPlanes();
        str += StringUtils::join(", ", planes.begin(), planes.end(), [](auto& plane)
        {
            return plane.toString();
        });
        return str + ")";
    }

    Frustum Frustum::operator*(const glm::mat4& trans) const noexcept
    {
        Frustum r(*this);
        r *= trans;
        return r;
    }

    Frustum& Frustum::operator*=(const glm::mat4& trans) noexcept
    {
        for(auto& corner : corners)
        {
            corner = trans * glm::vec4(corner, 1.0F);
        }
        return *this;
    }
} // namespace darmok
