#include <darmok/app.hpp>
#include <darmok/camera.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/math.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/render_scene.hpp>
#include <darmok/scene.hpp>
#include <darmok/shape.hpp>
#include <darmok/string.hpp>
#include <darmok/texture.hpp>
#include <darmok/transform.hpp>
#include <darmok/window.hpp>

#include "detail/scene.hpp"

#include <algorithm>
#include <bgfx/bgfx.h>
#include <bx/bx.h>
#include <bx/math.h>
#include <cstdint>
#include <darmok/convert.hpp>
#include <darmok/expected.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/scene_fwd.hpp>
#include <darmok/utils.hpp>
#include <entt/core/fwd.hpp>
#include <entt/entity/entity.hpp>
#include <format>
#include <functional>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_projection.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_uint2.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/string_cast.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <memory>
#include <optional>
#include <ranges>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

using namespace entt::literals;

namespace darmok
{
    ConstCameraDefinitionWrapper::ConstCameraDefinitionWrapper(const Definition& def) noexcept
        : _def{def}
    {
    }

    OptionalRef<const ConstCameraDefinitionWrapper::Any> ConstCameraDefinitionWrapper::getComponent(IdType typeId) const noexcept
    {
        const auto& components = _def->components();
        auto const itr = components.find(typeId);
        if(itr == components.end())
        {
            return std::nullopt;
        }
        return itr->second;
    }

    bool ConstCameraDefinitionWrapper::hasComponent(IdType typeId) const noexcept
    {
        const auto& components = _def->components();
        auto const itr = components.find(typeId);
        return itr != components.end();
    }

    std::vector<std::reference_wrapper<const ConstCameraDefinitionWrapper::Any>> ConstCameraDefinitionWrapper::getComponents() const noexcept
    {
        return protobuf::mapToSortedVector(_def->components());
    }

    CameraDefinitionWrapper::CameraDefinitionWrapper(Definition& def) noexcept
        : ConstCameraDefinitionWrapper(def), _def{def}
    {
    }

    bool CameraDefinitionWrapper::setComponent(const Message& comp) noexcept
    {
        auto typeId = protobuf::getTypeId(comp);
        auto const result = _def->mutable_components()->try_emplace(typeId);
        auto& component = result.first->second;
        if(protobuf::isAny(comp))
        {
            component = static_cast<const Any&>(comp);
        }
        else
        {
            if(!component.PackFrom(comp))
            {
                return false;
            }
        }
        return result.second;
    }

    bool CameraDefinitionWrapper::removeComponent(IdType typeId) noexcept
    {
        return _def->mutable_components()->erase(typeId) > 0;
    }

    std::vector<std::reference_wrapper<CameraDefinitionWrapper::Any>> CameraDefinitionWrapper::getComponents() noexcept
    {
        return protobuf::mapToSortedVector(*_def->mutable_components());
    }

    BaseCamera::BaseCamera(const glm::mat4& projMatrix) noexcept
        : _view{1.F}, _proj{projMatrix}, _projInv{glm::inverse(projMatrix)}, _projData{CameraOrthoData{}}, _viewport{0.F, 0.F, 1.F, 1.F}, _posUniform{"u_camPos", bgfx::UniformType::Vec4}
    {
    }

    Camera::Camera(const glm::mat4& projMatrix) noexcept
        : BaseCamera(projMatrix), _renderChain{*this}
    {
    }

    Camera::Camera(Camera&& other) noexcept
        : BaseCamera(std::move(other)), _renderChain{*this}
    {
    }

    entt::id_type Camera::getId() const noexcept
    {
        return getPtrId(this);
    }

    std::string Camera::getName() const noexcept
    {
        if(auto const trans = getTransform())
        {
            return trans->getName();
        }
        return StringUtils::format("{:X}", getId());
    }

    std::string Camera::toString() const noexcept
    {
        return "Camera(" + getName() + ", " + glm::to_string(getProjectionMatrix()) + ")";
    }

    Scene& Camera::getScene() noexcept
    {
        return *_scene;
    }

    const Scene& Camera::getScene() const noexcept
    {
        return *_scene;
    }

    bool Camera::isEnabled() const noexcept
    {
        if(_updateEnabled)
        {
            return *_updateEnabled;
        }
        return _enabled;
    }

    Camera& Camera::setEnabled(bool enabled) noexcept
    {
        _updateEnabled = enabled;
        return *this;
    }

    RenderChain& Camera::getRenderChain() noexcept
    {
        return _renderChain;
    }

    const RenderChain& Camera::getRenderChain() const noexcept
    {
        return _renderChain;
    }

    expected<bool, std::string> Camera::setRenderOutputSize(const glm::uvec2& size) noexcept
    {
        auto result = getRenderChain().setOutputSize(size);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        setBaseViewport(Viewport{size});
        return result;
    }

    std::shared_ptr<FrameBuffer> Camera::getRenderOutput() const noexcept
    {
        return getRenderChain().getOutput();
    }

    const glm::mat4& Camera::getProjectionMatrix() const noexcept
    {
        return _proj;
    }

    const glm::mat4& Camera::getProjectionInverse() const noexcept
    {
        return _projInv;
    }

    glm::mat4 Camera::getViewProjectionMatrix() const noexcept
    {
        return getProjectionMatrix() * getViewMatrix();
    }

    glm::mat4 Camera::getViewProjectionInverse() const noexcept
    {
        return getViewInverse() * getProjectionInverse();
    }

    BoundingBox Camera::getPlaneBounds(const Plane& plane) const noexcept
    {
        auto const botLeftRay = viewportPointToRay(glm::vec3(0));
        auto dbl = botLeftRay.intersect(plane);
        auto const botLeft = dbl ? botLeftRay * *dbl : glm::vec3(-bx::kFloatInfinity);
        auto const topRightRay = viewportPointToRay(glm::vec3(1));
        auto dtr = topRightRay.intersect(plane);
        auto const topRight = dtr ? topRightRay * *dtr : glm::vec3(bx::kFloatInfinity);

        auto const centerRay = viewportPointToRay(glm::vec3(0.5));
        return {botLeft, topRight};
    }

    const CameraProjectionData& Camera::getProjection() const noexcept
    {
        return _projData;
    }

    Camera& Camera::setProjection(const CameraProjectionData& data) noexcept
    {
        _projData = data;
        if(_app)
        {
            updateProjection();
        }
        return *this;
    }

    bool Camera::updateProjection() noexcept
    {
        if(!_app)
        {
            return false;
        }
        auto const vp = getCombinedViewport();
        auto* ptr = &_projData;
        if(auto const* winPersp = std::get_if<CameraPerspectiveData>(ptr))
        {
            float const aspect = vp.getAspectRatio();
            auto const proj = Math::perspective(winPersp->fovy, aspect, winPersp->near, winPersp->far);
            setProjectionMatrix(proj);
            return true;
        }
        if(auto const* winOrtho = std::get_if<CameraOrthoData>(ptr))
        {
            auto const proj = vp.ortho(winOrtho->center, winOrtho->near, winOrtho->far);
            setProjectionMatrix(proj);
            return true;
        }
        return false;
    }

    void Camera::setProjectionMatrix(const glm::mat4& matrix) noexcept
    {
        if(_proj == matrix)
        {
            return;
        }
        _proj = matrix;
        _projInv = glm::inverse(matrix);
        _transformChanged = true;
    }

    void Camera::onTransformChanged()
    {
        for(auto const& comp : _components)
        {
            comp.get()->onCameraTransformChanged();
        }
    }

    Camera& Camera::setCullingFilter(const EntityFilter& filter) noexcept
    {
        _cullingFilter = filter;
        return *this;
    }

    const EntityFilter& Camera::getCullingFilter() const noexcept
    {
        return _cullingFilter;
    }

    expected<void, std::string> Camera::init(Scene& scene, App& app) noexcept
    {
        _scene = scene;
        _app = app;

        auto result = _renderChain.init();
        if(!result)
        {
            return result;
        }

        std::vector<std::string> errors;
        for(auto const& comp : copyComponents())
        {
            auto result = comp->init(*this, scene, app);
            if(!result)
            {
                errors.emplace_back(std::move(result).error());
            }
        }
        return StringUtils::joinExpectedErrors(errors);
    }

    expected<bgfx::ViewId, std::string> Camera::renderReset(bgfx::ViewId viewId) noexcept
    {
        updateProjection();
        auto beforeResult = _renderChain.beforeRenderReset(viewId);
        if(!beforeResult)
        {
            return unexpected{std::move(beforeResult).error()};
        }
        viewId = *beforeResult;
        for(auto const& comp : copyComponents())
        {
            auto result = comp->renderReset(viewId);
            if(!result)
            {
                return result;
            }
            viewId = *result;
        }
        auto result = _renderChain.renderReset(viewId);
        if(!result)
        {
            return result;
        }
        viewId = *result;
        return viewId;
    }

    expected<void, std::string> Camera::render() noexcept
    {
        if(!_enabled)
        {
            return {};
        }
        if(!_renderChain.valid())
        {
            return {};
        }
        std::vector<std::string> errors;
        for(auto const& comp : copyComponents())
        {
            auto result = comp->render();
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        auto result = _renderChain.render();
        if(!result)
        {
            errors.push_back(std::move(result).error());
        }

        return StringUtils::joinExpectedErrors(errors);
    }

    expected<void, std::string> Camera::shutdown() noexcept
    {
        std::vector<std::string> errors;
        auto components = copyComponents();
        for(auto& component : std::views::reverse(components))
        {
            auto result = component->shutdown();
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        auto result = _renderChain.shutdown();
        if(!result)
        {
            errors.push_back(std::move(result).error());
        }
        return StringUtils::joinExpectedErrors(errors);
    }

    expected<void, std::string> Camera::update(float deltaTime) noexcept
    {
        if(_updateEnabled)
        {
            _enabled = *_updateEnabled;
            _updateEnabled.reset();
        }
        // refresh the projection first so that the components use an up to date one
        updateProjection();
        std::vector<std::string> errors;
        for(auto const& comp : copyComponents())
        {
            auto result = comp->update(deltaTime);
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        auto result = _renderChain.update(deltaTime);
        if(!result)
        {
            errors.push_back(std::move(result).error());
        }

        auto const view = getViewMatrix();
        if(_view != view)
        {
            _view = view;
            _transformChanged = true;
        }

        if(_transformChanged)
        {
            _transformChanged = false;
            onTransformChanged();
        }

        return StringUtils::joinExpectedErrors(errors);
    }

    std::string Camera::getViewName(std::string_view baseName) const noexcept
    {
        auto name = "Camera " + getName() + ": " + std::string{baseName};
        if(_scene)
        {
            name = "Scene " + _scene->getImpl().getDescName() + ": " + name;
        }
        return name;
    }

    void Camera::configureView(bgfx::ViewId viewId, std::string_view name, uint16_t clearFlags) const noexcept
    {
        bgfx::setViewName(viewId, getViewName(name).c_str());
        bgfx::setViewClear(viewId, clearFlags, 1.F, 0U);
        auto const writeBuffer = _renderChain.getInput();
        if(writeBuffer)
        {
            writeBuffer->configureView(viewId);
        }
        auto const vp = getCombinedViewport();
        vp.configureView(viewId);
    }

    void Camera::setViewTransform(bgfx::ViewId viewId) const noexcept
    {
        auto view = getViewMatrix();
        bgfx::setViewTransform(viewId, glm::value_ptr(view), glm::value_ptr(_proj));
    }

    void Camera::setEntityTransform(Entity entity, bgfx::Encoder& encoder, std::optional<glm::mat4> additionalTransform) const noexcept
    {
        std::optional<glm::mat4> mat;
        if(_scene)
        {
            if(auto const trans = _scene->getComponentInParent<const Transform>(entity))
            {
                mat = trans->getWorldMatrix();
            }
        }
        if(additionalTransform)
        {
            mat = mat ? *mat * *additionalTransform : additionalTransform;
        }
        if(mat)
        {
            encoder.setTransform(glm::value_ptr(*mat));
        }
    }

    expected<void, std::string> Camera::afterRender(const RenderContext& ctx) const noexcept
    {
        setViewTransform(ctx.viewId);
        std::vector<std::string> errors;
        for(auto const& comp : copyComponents())
        {
            auto result = comp->afterRender(ctx);
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        return StringUtils::joinExpectedErrors(errors);
    }

    bool Camera::shouldEntityBeCulled(Entity entity) const noexcept
    {
        for(auto const& comp : copyComponents())
        {
            if(comp->shouldEntityBeCulled(entity))
            {
                return true;
            }
        }
        return false;
    }

    void Camera::beforeRenderSubmit(const RenderContext& ctx) const noexcept
    {
        glm::vec4 pos{0, 0, 0, ctx.hasSceneDepth ? 1 : 0};
        if(auto const trans = getTransform())
        {
            pos = glm::vec4(trans->getWorldPosition(), pos.w);
        }
        ctx.encoder.setUniform(_posUniform, glm::value_ptr(pos));
        for(auto const& comp : copyComponents())
        {
            comp->beforeRenderSubmit(ctx);
        }
    }

    expected<void, std::string> Camera::beforeRenderEntity(Entity entity, const RenderContext& ctx) const noexcept
    {
        setEntityTransform(entity, ctx.encoder);

        std::vector<std::string> errors;
        for(auto const& comp : copyComponents())
        {
            auto result = comp->beforeRenderEntity(entity, ctx);
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        return StringUtils::joinExpectedErrors(errors);
    }

    expected<void, std::string> Camera::beforeRenderLight(const RenderContext& ctx) const noexcept
    {
        setViewTransform(ctx.viewId);

        std::vector<std::string> errors;
        for(auto const& comp : copyComponents())
        {
            auto result = comp->beforeRenderLight(ctx);
            if(!result)
            {
                errors.push_back(std::move(result).error());
            }
        }
        return StringUtils::joinExpectedErrors(errors);
    }

    expected<void, std::string> Camera::addComponent(std::unique_ptr<ICameraComponent> component) noexcept
    {
        if(auto type = component->getCameraComponentType())
        {
            auto result = removeComponent(type->hash());
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }
        }
        if(_scene)
        {
            auto result = component->init(*this, *_scene, *_app);
            if(!result)
            {
                return result;
            }
        }
        _components.push_back(std::move(component));
        return {};
    }

    struct CameraComponentTypeHashFinder final
    {
        entt::id_type type;

        bool operator()(const std::shared_ptr<ICameraComponent>& comp) const noexcept
        {
            if(auto typeInfo = comp->getCameraComponentType())
            {
                return typeInfo->hash() == type;
            }
            return false;
        }
    };

    Camera::Components Camera::copyComponents() const noexcept
    {
        return _components;
    }

    Camera::Components::iterator Camera::findComponent(entt::id_type type) noexcept
    {
        return std::ranges::find_if(_components,
                                    CameraComponentTypeHashFinder{type});
    }

    Camera::Components::const_iterator Camera::findComponent(entt::id_type type) const noexcept
    {
        return std::ranges::find_if(_components,
                                    CameraComponentTypeHashFinder{type});
    }

    expected<bool, std::string> Camera::removeComponent(entt::id_type type) noexcept
    {
        auto const itr = findComponent(type);
        if(itr == _components.end())
        {
            return false;
        }
        auto result = (*itr)->shutdown();
        _components.erase(itr);
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        return true;
    }

    bool Camera::hasComponent(entt::id_type type) const noexcept
    {
        auto const itr = findComponent(type);
        return itr != _components.end();
    }

    OptionalRef<ICameraComponent> Camera::getComponent(entt::id_type type) noexcept
    {
        auto const itr = findComponent(type);
        if(itr == _components.end())
        {
            return nullptr;
        }
        return **itr;
    }

    OptionalRef<const ICameraComponent> Camera::getComponent(entt::id_type type) const noexcept
    {
        auto const itr = findComponent(type);
        if(itr == _components.end())
        {
            return nullptr;
        }
        return **itr;
    }

    ConstCameraComponentRefs Camera::getComponents() const noexcept
    {
        ConstCameraComponentRefs refs;
        refs.reserve(_components.size());
        for(const auto& comp : _components)
        {
            refs.emplace_back(*comp);
        }
        return refs;
    }

    CameraComponentRefs Camera::getComponents() noexcept
    {
        CameraComponentRefs refs;
        refs.reserve(_components.size());
        for(auto const& comp : _components)
        {
            refs.emplace_back(*comp);
        }
        return refs;
    }

    Camera& Camera::setViewport(const glm::vec4& viewport) noexcept
    {
        if(_viewport != viewport)
        {
            _viewport = viewport;
            updateProjection();
        }
        return *this;
    }

    const glm::vec4& Camera::getViewport() const noexcept
    {
        return _viewport;
    }

    Camera& Camera::setBaseViewport(const std::optional<Viewport>& viewport) noexcept
    {
        if(_baseViewport != viewport)
        {
            _baseViewport = viewport;
            updateProjection();
            _renderChain.updateViewport();
        }
        return *this;
    }

    const std::optional<Viewport>& Camera::getBaseViewport() const noexcept
    {
        return _baseViewport;
    }

    Viewport Camera::getCombinedViewport() const noexcept
    {
        Viewport vp;
        if(_baseViewport)
        {
            vp = *_baseViewport;
        }
        else if(_scene)
        {
            vp = _scene->getCurrentViewport();
        }
        else if(_app)
        {
            vp = Viewport(_app->getWindow().getSize());
        }
        return vp * _viewport;
    }

    OptionalRef<Transform> Camera::getTransform() const noexcept
    {
        if(!_scene)
        {
            return nullptr;
        };
        auto const entity = _scene->getEntity(*this);
        if(entity == entt::null)
        {
            return nullptr;
        }
        return _scene->getComponent<Transform>(entity);
    }

    glm::mat4 Camera::getViewMatrix() const noexcept
    {
        if(auto const trans = getTransform())
        {
            return trans->getWorldInverse();
        }
        return glm::mat4(1);
    }

    glm::mat4 Camera::getViewInverse() const noexcept
    {
        if(auto const trans = getTransform())
        {
            return trans->getWorldMatrix();
        }
        return glm::mat4(1);
    }

    glm::mat4 Camera::getScreenViewMatrix() const noexcept
    {
        // y = -y since screen origin is the top-left corner
        static const glm::vec3 invy(1.F, -1.F, 1.F);
        return glm::scale(glm::mat4(1.F), invy) * getViewMatrix();
    }

    Ray Camera::screenPointToRay(const glm::vec3& point) const noexcept
    {
        return Ray::unproject(point, getScreenViewMatrix(), _proj, getCombinedViewport());
    }

    Ray Camera::viewportPointToRay(const glm::vec3& point) const noexcept
    {
        return Ray::unproject(point, getScreenViewMatrix(), _proj);
    }

    glm::vec3 Camera::worldToScreenPoint(const glm::vec3& point) const noexcept
    {
        return glm::project(point, getScreenViewMatrix(), _proj, getCombinedViewport().getValues());
    }

    glm::vec3 Camera::worldToViewportPoint(const glm::vec3& point) const noexcept
    {
        return glm::project(point, getScreenViewMatrix(), _proj, Viewport().getValues());
    }

    glm::vec3 Camera::screenToWorldPoint(const glm::vec3& point) const noexcept
    {
        return glm::unProject(point, getScreenViewMatrix(), _proj, getCombinedViewport().getValues());
    }

    glm::vec3 Camera::viewportToWorldPoint(const glm::vec3& point) const noexcept
    {
        return glm::unProject(point, getScreenViewMatrix(), _proj, Viewport().getValues());
    }

    glm::vec3 Camera::viewportToScreenPoint(const glm::vec3& point) const noexcept
    {
        auto const z = point.z;
        auto const p = getCombinedViewport().viewportToScreenPoint(point);
        return glm::vec3(p, z);
    }

    glm::vec3 Camera::screenToViewportPoint(const glm::vec3& point) const noexcept
    {
        auto const z = point.z;
        auto const p = getCombinedViewport().screenToViewportPoint(point);
        return glm::vec3(p, z);
    }

    bool Camera::isWorldPointVisible(const glm::vec3& point) const noexcept
    {
        auto const screenPoint = worldToViewportPoint(point);
        return screenPoint.x > 0.F && screenPoint.x < 1.F && screenPoint.y > 0.F && screenPoint.y < 1.F;
    }

    Viewport Camera::getRenderChainViewport() const noexcept
    {
        return getCombinedViewport();
    }

    OptionalRef<RenderChain> Camera::getRenderChainParent() const noexcept
    {
        if(_scene)
        {
            return _scene->getRenderChain();
        }
        return nullptr;
    }

    void Camera::onRenderChainChanged() noexcept
    {
        if(_app)
        {
            _app->requestRenderReset();
        }
    }

    expected<void, std::string> Camera::load(const Definition& def) noexcept
    {
        if(def.has_perspective_fovy())
        {
            setPerspective(def.perspective_fovy(), def.near(), def.far());
        }
        else
        {
            setOrtho(convert<glm::vec2>(def.ortho_center()), def.near(), def.far());
        }
        if(def.has_viewport())
        {
            setViewport(convert<glm::vec4>(def.viewport()));
        }
        return {};
    }

    Camera::Definition Camera::createDefinition()
    {
        Definition def;
        def.set_perspective_fovy(glm::radians(60.F));
        def.set_near(0.3F);
        def.set_far(100.F);

        return def;
    }

    Camera::Definition Camera::getDefinition() const noexcept
    {
        Definition def;
        if (auto persp = std::get_if<CameraPerspectiveData>(&_projData))
        {
            def.set_perspective_fovy(persp->fovy);
            def.set_near(persp->near);
            def.set_far(persp->far);
        }
        else if (auto ortho = std::get_if<CameraOrthoData>(&_projData))
        {
            *def.mutable_ortho_center() = convert<protobuf::Vec2>(ortho->center);
            def.set_near(ortho->near);
            def.set_far(ortho->far);
        }
        *def.mutable_viewport() = convert<protobuf::Vec4>(_viewport);
        return def;
    }

    Camera& Camera::setPerspective(float fovy, float near, float far) noexcept
    {
        return setProjection(CameraPerspectiveData{.fovy = fovy, .near = near, .far = far});
    }

    Camera& Camera::setOrtho(const glm::vec2& center, float near, float far) noexcept
    {
        return setProjection(CameraOrthoData{.center = center, .near = near, .far = far});
    }

    EntityView Camera::getEntities(const EntityFilter& filter) const noexcept
    {
        return getScene().getEntities(filter & getCullingFilter());
    }
} // namespace darmok
