#pragma once

#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/glm.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/scene_fwd.hpp>

#include <glm/detail/type_quat.hpp>
#include <unordered_set>

namespace darmok
{
    namespace protobuf
    {
        class Transform;
    }

    class ConstTransformDefinitionWrapper
    {
      public:
        using Definition = protobuf::Transform;
        ConstTransformDefinitionWrapper(const Definition& def) noexcept;
        glm::mat4 getLocalMatrix() noexcept;

      private:
        const Definition& _def;
    };

    class TransformDefinitionWrapper final : public ConstTransformDefinitionWrapper
    {
      public:
        TransformDefinitionWrapper(Definition& def) noexcept;
        TransformDefinitionWrapper& setLocalMatrix(const glm::mat4& mat) noexcept;
        TransformDefinitionWrapper& setParent(EntityId parentEntity) noexcept;
        TransformDefinitionWrapper& setName(const std::string& name) noexcept;

      private:
        Definition& _def;
    };

    class IComponentLoadContext;

    class DARMOK_EXPORT Transform final
    {
      public:
        // needed to guarantee parent-children refs
        static constexpr auto in_place_delete = true;

        Transform(const glm::mat4& mat, const OptionalRef<Transform>& parent = std::nullopt) noexcept;
        Transform(const glm::vec3& position = glm::vec3(), const glm::quat& rotation = glm::vec3(), const glm::vec3& scale = glm::vec3(1), const OptionalRef<Transform>& parent = std::nullopt) noexcept;
        ~Transform() noexcept;
        Transform& operator=(const Transform& other) noexcept;
        [[nodiscard]] std::string toString() const noexcept;

        [[nodiscard]] const std::string& getName() const noexcept;
        Transform& setName(const std::string& name) noexcept;

        [[nodiscard]] const glm::vec3& getPosition() const noexcept;
        [[nodiscard]] const glm::quat& getRotation() const noexcept;
        [[nodiscard]] const glm::vec3& getScale() const noexcept;
        Transform& setPosition(const glm::vec3& v) noexcept;
        Transform& setRotation(const glm::quat& v) noexcept;
        Transform& setScale(const glm::vec3& v) noexcept;
        Transform& setLocalMatrix(const glm::mat4& v) noexcept;

        [[nodiscard]] glm::vec3 getWorldPosition() const noexcept;
        [[nodiscard]] glm::vec3 getWorldScale() const noexcept;
        [[nodiscard]] glm::quat getWorldRotation() const noexcept;
        [[nodiscard]] glm::vec3 getWorldDirection() const noexcept;
        [[nodiscard]] glm::vec3 worldToLocalPoint(const glm::vec3& point) const noexcept;
        [[nodiscard]] glm::vec3 localToWorldPoint(const glm::vec3& point) const noexcept;

        [[nodiscard]] OptionalRef<Transform> getParent() const noexcept;
        Transform& setParent(const OptionalRef<Transform>& parent) noexcept;

        using Children = std::unordered_set<std::reference_wrapper<Transform>>;
        [[nodiscard]] const Children& getChildren() const noexcept;

        [[nodiscard]] const glm::mat4& getLocalMatrix() const noexcept;
        [[nodiscard]] const glm::mat4& getLocalInverse() const noexcept;

        [[nodiscard]] const glm::mat4& getWorldMatrix() const noexcept;
        [[nodiscard]] const glm::mat4& getWorldInverse() const noexcept;

        bool update() noexcept;
        void reset() noexcept;

        [[nodiscard]] glm::vec3 getEulerAngles() const noexcept;
        [[nodiscard]] glm::vec3 getForward() const noexcept;
        [[nodiscard]] glm::vec3 getRight() const noexcept;
        [[nodiscard]] glm::vec3 getUp() const noexcept;

        Transform& setEulerAngles(const glm::vec3& v) noexcept;
        Transform& rotate(const glm::vec3& v) noexcept;
        Transform& rotateAround(const glm::vec3& point, const glm::vec3& axis, float angle) noexcept;
        Transform& lookDir(const glm::vec3& v, const glm::vec3& up = glm::vec3(0, 1, 0)) noexcept;
        Transform& lookAt(const glm::vec3& v, const glm::vec3& up = glm::vec3(0, 1, 0)) noexcept;
        Transform& setForward(const glm::vec3& v) noexcept;

        // serialization
        using Definition = protobuf::Transform;
        expected<void, std::string> load(const Definition& def, IComponentLoadContext& ctxt);

        Transform& setPositionRotationScale(const Definition& def) noexcept;
        static Definition createDefinition() noexcept;
        [[nodiscard]] Definition getDefinition() const noexcept;

      private:
        // should not use PIMPL here since we want consecutive memory
        glm::vec3 _position;
        glm::quat _rotation;
        glm::vec3 _scale;
        std::string _name;

        glm::mat4 _localMatrix;
        glm::mat4 _localInverse;
        glm::mat4 _worldMatrix;
        glm::mat4 _worldInverse;

        bool _matrixChanged;
        bool _parentChanged;
        OptionalRef<Transform> _parent;
        Children _children;

        void setMatrixChanged() noexcept;
        void setParentChanged() noexcept;
        void setChildrenParentChanged() noexcept;
    };
} // namespace darmok
