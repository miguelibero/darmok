#pragma once

#include <darmok/export.h>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf/camera.pb.h>
#include <darmok/render_debug.hpp>
#include <darmok/render_scene.hpp>

#include <memory>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <bgfx/bgfx.h>

namespace darmok
{
    class Program;
    class Mesh;
    struct MeshData;
    class FrameBuffer;
    struct BoundingBox;

    class DARMOK_EXPORT OcclusionCuller final : public ITypeCameraComponent<OcclusionCuller>
    {
      public:
        using Definition = protobuf::OcclusionCuller;

        static Definition createDefinition() noexcept;

        explicit OcclusionCuller(const Definition& def = createDefinition()) noexcept;
        ~OcclusionCuller() noexcept override;
        expected<void, std::string> init(Camera& cam, Scene& scene, App& app) noexcept override;
        expected<void, std::string> load(const Definition& def) noexcept;
        expected<bgfx::ViewId, std::string> renderReset(bgfx::ViewId viewId) noexcept override;
        expected<void, std::string> render() noexcept override;
        expected<void, std::string> shutdown() noexcept override;
        bool shouldEntityBeCulled(Entity entity) noexcept override;

      private:
        struct QueryData
        {
            bgfx::OcclusionQueryHandle handle;
            uint32_t graceFrames;
            uint32_t invisibleFrames;
        };

        OptionalRef<Camera> _cam;
        OptionalRef<Scene> _scene;
        std::optional<bgfx::ViewId> _viewId;
        Definition _def;
        std::shared_ptr<Program> _prog;
        // unit box shared by all the queries and occluders, scaled with the transform
        std::unique_ptr<Mesh> _boxMesh;
        std::unique_ptr<FrameBuffer> _frameBuffer;
        std::unordered_map<Entity, QueryData> _queries;
        std::vector<bgfx::OcclusionQueryHandle> _freeQueries;

        expected<void, std::string> updateQueries() noexcept;
        expected<void, std::string> submitBox(bgfx::Encoder& encoder, bgfx::ViewId viewId, Entity entity,
                                              const BoundingBox& bounds, uint64_t state, std::optional<bgfx::OcclusionQueryHandle> query = std::nullopt) noexcept;
        QueryData& getQuery(Entity entity) noexcept;
        void updateQueryState(QueryData& query) noexcept;
        void onRenderableDestroyed(EntityRegistry& registry, Entity entity) noexcept;
        void clearQueries() noexcept;
    };

    class DARMOK_EXPORT FrustumCuller final : public ITypeCameraComponent<FrustumCuller>
    {
      public:
        using Definition = protobuf::FrustumCuller;

        static Definition createDefinition() noexcept;

        expected<void, std::string> init(Camera& cam, Scene& scene, App& app) noexcept override;
        expected<void, std::string> load(const Definition& def) noexcept;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> update(float deltaTime) noexcept override;
        bool shouldEntityBeCulled(Entity entity) noexcept override;

      private:
        OptionalRef<Camera> _cam;
        OptionalRef<Scene> _scene;
        std::unordered_set<Entity> _culled;

        void updateCulled() noexcept;
    };

    class DARMOK_EXPORT CullingDebugRenderer final : public ITypeCameraComponent<CullingDebugRenderer>
    {
      public:
        using Definition = protobuf::CullingDebugRenderer;

        static Definition createDefinition() noexcept;

        CullingDebugRenderer(const OptionalRef<const Camera>& mainCam = nullptr) noexcept;
        expected<void, std::string> init(Camera& cam, Scene& scene, App& app) noexcept override;
        expected<void, std::string> load(const Definition& def) noexcept;
        expected<void, std::string> shutdown() noexcept override;
        expected<void, std::string> afterRender(const RenderContext& ctx) noexcept override;

      private:
        OptionalRef<const Camera> _mainCam;
        OptionalRef<Camera> _cam;
        OptionalRef<Scene> _scene;
        DebugRenderer _debugRender;
    };
} // namespace darmok
