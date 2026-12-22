#include <darmok/data.hpp>
#include <darmok/glm_serialize.hpp>
#include <darmok/mesh_core.hpp>
#include <darmok/protobuf/program.pb.h>
#include <darmok/shape.hpp>
#include <darmok/vertex.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtx/component_wise.hpp>
#include <glm/gtx/norm.hpp>
#include <ranges>

#include "detail/mesh_core.hpp"
#include <algorithm>
#include <bgfx/bgfx.h>
#include <bgfx/defines.h>
#include <bx/bx.h>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <darmok/color.hpp>
#include <darmok/color_fwd.hpp>
#include <darmok/convert.hpp>
#include <darmok/expected.hpp>
#include <darmok/vertex_fwd.hpp>
#include <functional>
#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/scalar_constants.hpp>
#include <glm/ext/vector_float4.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>
#include <memory>
#include <meshoptimizer.h>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace darmok
{
    uint16_t MeshConfig::getFlags() const noexcept
    {
        uint16_t flags = 0;
        if(index32)
        {
            flags |= BGFX_BUFFER_INDEX32;
        }
        return flags;
    }

    size_t MeshConfig::getIndexSize() const noexcept
    {
        if(index32)
        {
            return 4;
        }
        return sizeof(VertexIndex);
    }

    MeshConfig MeshConfig::fromDefinition(const Definition& def) noexcept
    {
        return {
            .type = def.type(),
            .index32 = def.index32(),
        };
    }

    ConstMeshSourceWrapper::ConstMeshSourceWrapper(const Source& src) noexcept
        : _src{src}
    {
    }

    [[nodiscard]] BoundingBox ConstMeshSourceWrapper::getBoundingBox() const noexcept
    {
        if(_src->has_sphere())
        {
            return convert<Sphere>(_src->sphere().shape()).getBoundingBox();
        }
        else if(_src->has_cube())
        {
            return convert<Cube>(_src->cube().shape()).getBoundingBox();
        }
        else if(_src->has_capsule())
        {
            return convert<Capsule>(_src->capsule().shape()).getBoundingBox();
        }
        else if(_src->has_rectangle())
        {
            return convert<Rectangle>(_src->rectangle().shape()).getBoundingBox();
        }
        else if(_src->has_cone())
        {
            return convert<Cone>(_src->cone().shape()).getBoundingBox();
        }
        else if(_src->has_cylinder())
        {
            return convert<Cylinder>(_src->cylinder().shape()).getBoundingBox();
        }
        else if(_src->has_data())
        {
            BoundingBox bounds;

            auto& vertices = _src->data().vertices();
            if(vertices.empty())
            {
                return bounds;
            }

            bounds = BoundingBox::everything();

            for(const auto& vertex : vertices)
            {
                const auto position = convert<glm::vec3>(vertex.position());
                bounds.min = glm::max(bounds.min, position);
                bounds.max = glm::min(bounds.max, position);
            }

            return bounds;
        }
        return {};
    }

    MeshSourceWrapper::MeshSourceWrapper(Source& src) noexcept
        : ConstMeshSourceWrapper(src), _src{src}
    {
    }

    ConstMeshDefinitionWrapper::ConstMeshDefinitionWrapper(const Definition& def) noexcept
        : _def{def}
    {
    }

    [[nodiscard]] BoundingBox ConstMeshDefinitionWrapper::getBoundingBox() const noexcept
    {
        BoundingBox bounds;

        if(_def->vertices().empty())
        {
            return bounds;
        }

        auto layout = ConstVertexLayoutWrapper{_def->vertex_layout()}.getBgfx();

        if(!layout.has(bgfx::Attrib::Position))
        {
            return bounds;
        }

        float p[4] = {};
        uint32_t vertexNum = _def->vertices().size() / layout.getStride();

        for(uint32_t i = 0; i < vertexNum; ++i)
        {
            bgfx::vertexUnpack(
                p,
                bgfx::Attrib::Position,
                layout,
                _def->vertices().data(),
                i);

            const glm::vec3 position(p[0], p[1], p[2]);
            bounds.min = glm::max(bounds.min, position);
            bounds.max = glm::min(bounds.max, position);
        }

        return bounds;
    }

    MeshDefinitionWrapper::MeshDefinitionWrapper(Definition& def) noexcept
        : ConstMeshDefinitionWrapper(def), _def{def}
    {
    }

    expected<Mesh::StaticMode, std::string> Mesh::StaticMode::create(const bgfx::VertexLayout& layout, DataView vertices, DataView indices, Config config) noexcept
    {
        StaticMode mode;
        if(vertices.empty())
        {
            return mode;
        }
        auto const flags = config.getFlags();
        mode.vertexBuffer = {vertices.copyMem(), layout, flags};
        if(!indices.empty())
        {
            mode.indexBuffer = {indices.copyMem(), flags};
        }
        return mode;
    }

    expected<void, std::string> Mesh::StaticMode::render(bgfx::Encoder& encoder, RenderConfig config) const noexcept
    {
        if(!vertexBuffer)
        {
            return unexpected<std::string>{"invalid vertex buffer"};
        }
        encoder.setVertexBuffer(config.vertexStream, vertexBuffer, config.startVertex, config.numVertices);
        if(indexBuffer)
        {
            encoder.setIndexBuffer(indexBuffer, config.startIndex, config.numIndices);
        }
        return {};
    }

    expected<Mesh::DynamicMode, std::string> Mesh::DynamicMode::create(const bgfx::VertexLayout& layout, DataView vertices, DataView indices, Config config) noexcept
    {
        uint16_t const flags = config.getFlags() | BGFX_BUFFER_ALLOW_RESIZE;
        if(vertices.empty())
        {
            return unexpected<std::string>{"empty vertex data"};
        }
        DynamicMode mode;
        mode.vertexBuffer = {vertices.copyMem(), layout, flags};
        if(!indices.empty())
        {
            mode.indexBuffer = {indices.copyMem(), flags};
        }
        return mode;
    }

    expected<void, std::string> Mesh::DynamicMode::render(bgfx::Encoder& encoder, RenderConfig config) const noexcept
    {
        if(!vertexBuffer)
        {
            return unexpected<std::string>{"invalid vertex buffer"};
        }
        encoder.setVertexBuffer(config.vertexStream, vertexBuffer, config.startVertex, config.numVertices);
        if(indexBuffer)
        {
            encoder.setIndexBuffer(indexBuffer, config.startIndex, config.numIndices);
        }
        return {};
    }

    expected<Mesh::TransientMode, std::string> Mesh::TransientMode::create(const bgfx::VertexLayout& layout, DataView vertices, DataView indices, Config config) noexcept
    {
        TransientMode mode;
        auto vertexResult = TransientVertexBuffer::create(vertices, layout);
        if(!vertexResult)
        {
            return unexpected{std::move(vertexResult).error()};
        }
        mode.vertexBuffer = std::move(*vertexResult);

        if(!indices.empty())
        {
            auto indexResult = TransientIndexBuffer::create(indices, config.index32);
            if(!indexResult)
            {
                return unexpected{std::move(indexResult).error()};
            }
            mode.indexBuffer = std::move(*indexResult);
        }
        return mode;
    }

    expected<void, std::string> Mesh::TransientMode::render(bgfx::Encoder& encoder, RenderConfig config) const noexcept
    {
        encoder.setVertexBuffer(config.vertexStream, &vertexBuffer.get(), config.startVertex, config.numVertices);
        if(config.numIndices > 0)
        {
            encoder.setIndexBuffer(&indexBuffer.get(), config.startIndex, config.numIndices);
        }
        return {};
    }

    expected<Mesh, std::string> Mesh::load(const bgfx::VertexLayout& layout, DataView vertices, DataView indices, Config config) noexcept
    {
        auto modeResult = createMode(config.type, layout, vertices, indices, config);
        if(!modeResult)
        {
            return unexpected(modeResult.error());
        }
        return Mesh{config.type, std::move(*modeResult), layout,
                    layout.getStride() != 0 ? vertices.size() / layout.getStride() : 0,
                    config.getIndexSize() != 0 ? indices.size() / config.getIndexSize() : 0,
                    config.getIndexSize()};
    }

    expected<Mesh, std::string> Mesh::load(const bgfx::VertexLayout& layout, DataView vertices, Config config) noexcept
    {
        return load(layout, vertices, DataView{}, config);
    }

    expected<Mesh, std::string> Mesh::load(const Definition& def) noexcept
    {
        return load(ConstVertexLayoutWrapper{def.vertex_layout()}.getBgfx(),
                    DataView{def.vertices()}, DataView{def.indices()}, Config::fromDefinition(def));
    }

    expected<Mesh::Mode, std::string> Mesh::createMode(Type type, const bgfx::VertexLayout& layout, DataView vertices, DataView indices, Config config) noexcept
    {
        switch(type)
        {
        case Definition::Dynamic:
            return DynamicMode::create(layout, vertices, indices, config);
        case Definition::Transient:
            return TransientMode::create(layout, vertices, indices, config);
        case Definition::Static:
            return StaticMode::create(layout, vertices, indices, config);
        default:
            return unexpected<std::string>{"unknown mesh type"};
        }
    }

    Mesh::Mesh(Type type, Mode mode, const bgfx::VertexLayout& layout, size_t vertNum, size_t idxNum, size_t indexSize) noexcept
        : _type{type}, _mode{std::move(mode)}, _layout{layout}, _vertNum{vertNum}, _idxNum{idxNum}, _indexSize{indexSize}
    {
    }

    const bgfx::VertexLayout& Mesh::getVertexLayout() const noexcept
    {
        return _layout;
    }

    Mesh::Source Mesh::createSource() noexcept
    {
        Source src;
        src.set_name("Default Shape");
        auto& sphere = *src.mutable_sphere();
        sphere.mutable_shape()->set_radius(1.F);
        sphere.set_lod(32);
        return src;
    }

    Mesh::Definition Mesh::createDefinition() noexcept
    {
        Definition def;
        // TODO:
        return def;
    }

    std::string Mesh::toString() const noexcept
    {
        auto const stride = _layout.getStride();
        return "Mesh(" + std::to_string(_vertNum) + " vertices, " + std::to_string(stride) + " stride, " + std::to_string(_idxNum) + " indices)";
    }

    void MeshRenderConfig::fix(uint32_t maxVertices, uint32_t maxIndices) noexcept
    {
        auto const available = [](uint32_t total, uint32_t start)
        {
            return start < total ? total - start : 0U;
        };
        auto max = available(maxVertices, startVertex);
        if(numVertices == 0 || numVertices > max)
        {
            numVertices = max;
        }
        max = available(maxIndices, startIndex);
        if(numIndices == 0 || numIndices > max)
        {
            numIndices = max;
        }
    }

    expected<void, std::string> Mesh::render(bgfx::Encoder& encoder, RenderConfig config) const noexcept
    {
        return catchExceptions([&] -> expected<void, std::string>
        {
            config.fix(static_cast<uint32_t>(_vertNum), static_cast<uint32_t>(_idxNum));
            if(config.numVertices == 0)
            {
                return {};
            }
            return std::visit([&](const auto& mode)
            {
                return mode.render(encoder, config);
            }, _mode);
        });
    }

    bool Mesh::empty() const noexcept
    {
        return _vertNum == 0;
    }

    uint16_t Mesh::getVertexHandleIndex() const noexcept
    {
        return std::visit([](const auto& data)
        {
            return data.vertexBuffer.idx();
        }, _mode);
    }

    expected<void, std::string> Mesh::updateVertices(DataView data, uint32_t offset) noexcept
    {
        if(auto const* dynamic = std::get_if<DynamicMode>(&_mode))
        {
            bgfx::update(dynamic->vertexBuffer, offset, data.copyMem());
            if(auto const stride = _layout.getStride(); stride != 0)
            {
                _vertNum = std::max(_vertNum, static_cast<size_t>(offset) + (data.size() / stride));
            }
            return {};
        }
        return unexpected<std::string>{"mesh is not dynamic"};
    }

    expected<void, std::string> Mesh::updateIndices(DataView data, uint32_t offset) noexcept
    {
        if(auto const* dynamic = std::get_if<DynamicMode>(&_mode))
        {
            bgfx::update(dynamic->indexBuffer, offset, data.copyMem());
            if(_indexSize != 0)
            {
                _idxNum = std::max(_idxNum, static_cast<size_t>(offset) + (data.size() / _indexSize));
            }
            return {};
        }
        return unexpected<std::string>{"mesh is not dynamic"};
    }

    MeshData::MeshData(MeshType type) noexcept
        : type{type}
    {
    }

    const bgfx::VertexLayout& MeshData::getDefaultVertexLayout() noexcept
    {
        static bgfx::VertexLayout layout;
        if(layout.getStride() == 0)
        {
            layout.begin()
                .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
                .add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float)
                .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
                .add(bgfx::Attrib::Tangent, 3, bgfx::AttribType::Float)
                .add(bgfx::Attrib::Bitangent, 3, bgfx::AttribType::Float)
                .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
                .end();
        }
        return layout;
    }

    bool MeshData::empty() const noexcept
    {
        return vertices.empty();
    }

    void MeshData::clear() noexcept
    {
        vertices.clear();
        indices.clear();
    }

    MeshData& MeshData::setName(std::string_view name) noexcept
    {
        _name = name;
        return *this;
    }

    const std::string& MeshData::getName() const noexcept
    {
        return _name;
    }

    void MeshData::exportData(const bgfx::VertexLayout& vertexLayout, Data& vertexData, Data& indexData, bool index32) const noexcept
    {
        VertexDataWriter writer{vertexLayout, static_cast<uint32_t>(vertices.size())};

        uint32_t i = 0;
        for(const auto& vertex : vertices)
        {
            writer.write(bgfx::Attrib::Position, i, vertex.position);
            writer.write(bgfx::Attrib::TexCoord0, i, vertex.texCoord);
            writer.write(bgfx::Attrib::Normal, i, vertex.normal);
            writer.write(bgfx::Attrib::Tangent, i, vertex.tangent);
            auto bitangent = vertex.bitangent;
            if(glm::length2(bitangent) == 0.F)
            {
                bitangent = glm::cross(vertex.normal, vertex.tangent);
            }
            writer.write(bgfx::Attrib::Bitangent, i, bitangent);
            writer.write(bgfx::Attrib::Color0, i, vertex.color);

            glm::vec4 weights{1, 0, 0, 0};
            glm::vec4 boneIndices{-1};
            int j = 0;
            auto weightVector = vertex.weights;
            std::ranges::sort(weightVector, std::greater{}, &MeshDataWeight::value);
            for(auto const& weight : weightVector)
            {
                if(weight.value <= 0.F)
                {
                    continue;
                }
                boneIndices[j] = weight.boneIndex;
                weights[j] = weight.value;
                if(++j > 3)
                {
                    // TODO: maybe return error?
                    break;
                }
            }
            if(j > 0)
            {
                weights /= weights.x + weights.y + weights.z + weights.w;
            }
            writer.write(bgfx::Attrib::Indices, i, boneIndices);
            writer.write(bgfx::Attrib::Weight, i, weights);

            ++i;
        }

        vertexData = writer.finish();

        if(index32)
        {
            indexData = DataView{indices};
            return;
        }
        std::vector<VertexIndex> narrowIndices;
        narrowIndices.reserve(indices.size());
        for(auto const idx : indices)
        {
            narrowIndices.push_back(static_cast<VertexIndex>(idx));
        }
        indexData = DataView{narrowIndices};
    }

    Mesh::Definition MeshData::createDefinition(const bgfx::VertexLayout& vertexLayout, const Mesh::Config& config) const noexcept
    {
        Mesh::Definition def;
        def.set_name(_name);
        def.set_type(type);
        bool const index32 = config.index32 || this->vertices.size() > std::numeric_limits<VertexIndex>::max();
        def.set_index32(index32);

        VertexLayoutWrapper{*def.mutable_vertex_layout()}.read(vertexLayout);

        Data vertexData;
        Data indexData;
        exportData(vertexLayout, vertexData, indexData, index32);
        *def.mutable_vertices() = std::move(vertexData).toString();
        *def.mutable_indices() = std::move(indexData).toString();
        *def.mutable_bounds() = convert<protobuf::BoundingBox>(getBounds());
        return def;
    }

    expected<Mesh, std::string> MeshData::createMesh(const bgfx::VertexLayout& vertexLayout, const Mesh::Config& config) const noexcept
    {
        return Mesh::load(createDefinition(vertexLayout, config));
    }

    std::shared_ptr<Mesh::Definition> MeshData::createSharedDefinition(const bgfx::VertexLayout& vertexLayout, const Mesh::Config& config) const noexcept
    {
        return std::make_shared<Mesh::Definition>(createDefinition(vertexLayout, config));
    }

    expected<std::shared_ptr<Mesh>, std::string> MeshData::createSharedMesh(const bgfx::VertexLayout& vertexLayout, const Mesh::Config& config) const noexcept
    {
        auto result = Mesh::load(createDefinition(vertexLayout, config));
        if(!result)
        {
            return unexpected{std::move(result).error()};
        }
        return std::make_shared<Mesh>(std::move(*result));
    }

    const std::vector<MeshData::Index> MeshData::_cuboidTriangleIndices{
        0,
        2,
        1,
        2,
        0,
        3,
        4,
        6,
        5,
        6,
        4,
        7,
        8,
        10,
        9,
        10,
        8,
        11,
        12,
        14,
        13,
        14,
        12,
        15,
        16,
        18,
        17,
        18,
        16,
        19,
        20,
        22,
        21,
        22,
        20,
        23,
    };

    MeshData::MeshData(const Cube& cube, FillType type) noexcept
    {
        const static std::vector<Vertex> basicVertices = {
            {.position = {1, 1, 1}, .texCoord = {0, 0}, .normal = {0, 0, 1}, .tangent = {1, 0, 0}},
            {.position = {0, 1, 1}, .texCoord = {1, 0}, .normal = {0, 0, 1}, .tangent = {1, 0, 0}},
            {.position = {0, 0, 1}, .texCoord = {1, 1}, .normal = {0, 0, 1}, .tangent = {1, 0, 0}},
            {.position = {1, 0, 1}, .texCoord = {0, 1}, .normal = {0, 0, 1}, .tangent = {1, 0, 0}},
            {.position = {1, 1, 0}, .texCoord = {0, 0}, .normal = {0, 0, -1}, .tangent = {-1, 0, 0}},
            {.position = {1, 0, 0}, .texCoord = {1, 0}, .normal = {0, 0, -1}, .tangent = {-1, 0, 0}},
            {.position = {0, 0, 0}, .texCoord = {1, 1}, .normal = {0, 0, -1}, .tangent = {-1, 0, 0}},
            {.position = {0, 1, 0}, .texCoord = {0, 1}, .normal = {0, 0, -1}, .tangent = {-1, 0, 0}},
            {.position = {1, 1, 1}, .texCoord = {0, 0}, .normal = {0, 1, 0}, .tangent = {0, 0, 1}},
            {.position = {1, 1, 0}, .texCoord = {1, 0}, .normal = {0, 1, 0}, .tangent = {0, 0, 1}},
            {.position = {0, 1, 0}, .texCoord = {1, 1}, .normal = {0, 1, 0}, .tangent = {0, 0, 1}},
            {.position = {0, 1, 1}, .texCoord = {0, 1}, .normal = {0, 1, 0}, .tangent = {0, 0, 1}},
            {.position = {1, 0, 1}, .texCoord = {0, 0}, .normal = {0, -1, 0}, .tangent = {0, 0, -1}},
            {.position = {0, 0, 1}, .texCoord = {1, 0}, .normal = {0, -1, 0}, .tangent = {0, 0, -1}},
            {.position = {0, 0, 0}, .texCoord = {1, 1}, .normal = {0, -1, 0}, .tangent = {0, 0, -1}},
            {.position = {1, 0, 0}, .texCoord = {0, 1}, .normal = {0, -1, 0}, .tangent = {0, 0, -1}},
            {.position = {1, 1, 1}, .texCoord = {0, 0}, .normal = {1, 0, 0}, .tangent = {0, 1, 0}},
            {.position = {1, 0, 1}, .texCoord = {1, 0}, .normal = {1, 0, 0}, .tangent = {0, 1, 0}},
            {.position = {1, 0, 0}, .texCoord = {1, 1}, .normal = {1, 0, 0}, .tangent = {0, 1, 0}},
            {.position = {1, 1, 0}, .texCoord = {0, 1}, .normal = {1, 0, 0}, .tangent = {0, 1, 0}},
            {.position = {0, 1, 1}, .texCoord = {0, 0}, .normal = {-1, 0, 0}, .tangent = {0, -1, 0}},
            {.position = {0, 1, 0}, .texCoord = {1, 0}, .normal = {-1, 0, 0}, .tangent = {0, -1, 0}},
            {.position = {0, 0, 0}, .texCoord = {1, 1}, .normal = {-1, 0, 0}, .tangent = {0, -1, 0}},
            {.position = {0, 0, 1}, .texCoord = {0, 1}, .normal = {-1, 0, 0}, .tangent = {0, -1, 0}},
        };

        vertices = basicVertices;
        indices = _cuboidTriangleIndices;

        if(type == Mesh::Definition::FillOutline)
        {
            convertQuadIndicesToLine();
        }

        if(cube.size.x == 0.F || cube.size.y == 0.F || cube.size.z == 0.F)
        {
            for(auto& vertex : vertices)
            {
                vertex.position = cube.origin;
            }
            return;
        }

        auto trans = glm::scale(glm::mat4(1), cube.size);
        trans = glm::translate(trans, (cube.origin / cube.size) - glm::vec3(0.5F));
        *this *= trans;
    }

    MeshData::MeshData(const BoundingBox& bbox, FillType type) noexcept
        : MeshData(Cube{bbox}, type)
    {
    }

    void MeshData::setupBasicRectangle() noexcept
    {
        static const std::vector<MeshData::Vertex> basicVertices = {
            {.position = {0.5F, 0.5F, 0}, .texCoord = {1, 0}, .normal = {0, 0, -1}, .tangent = {1, 0, 0}},
            {.position = {0.5F, -0.5F, 0}, .texCoord = {1, 1}, .normal = {0, 0, -1}, .tangent = {1, 0, 0}},
            {.position = {-0.5F, -0.5F, 0}, .texCoord = {0, 1}, .normal = {0, 0, -1}, .tangent = {1, 0, 0}},
            {.position = {-0.5F, 0.5F, 0}, .texCoord = {0, 0}, .normal = {0, 0, -1}, .tangent = {1, 0, 0}},
        };
        static const std::vector<Index> basicIndices = {0, 2, 1, 2, 0, 3};
        vertices = basicVertices;
        indices = basicIndices;
    }

    MeshData::MeshData(const Rectangle& rect, FillType type) noexcept
    {
        setupBasicRectangle();

        if(type == Mesh::Definition::FillOutline)
        {
            convertQuadIndicesToLine();
        }

        if(rect.size.x == 0.F || rect.size.y == 0.F)
        {
            for(auto& vertex : vertices)
            {
                vertex.position = glm::vec3{rect.origin, 0};
            }
            return;
        }

        auto trans = glm::scale(glm::mat4{1}, glm::vec3{rect.size, 1.F});
        trans = glm::translate(trans, glm::vec3{rect.origin / rect.size, 0});
        *this *= trans;
    }

    MeshData::MeshData(const Circle& circle, FillType type, unsigned int lod) noexcept
    {
        lod = std::max(lod, 3U);
        // the center vertex comes first when filling, the ring starts after it
        const unsigned int ringOffset = type == Mesh::Definition::FillTriangles ? 1 : 0;
        if(type == Mesh::Definition::FillTriangles)
        {
            vertices.emplace_back(
                glm::vec3{0.0F, 0.0F, 0.0F},
                glm::vec2{0.5F, 0.5F},
                glm::vec3{0.0F, 0.0F, -1.0F});
        }

        for(int i = 0; std::cmp_less(i, lod); ++i)
        {
            float const angle = 2.0F * glm::pi<float>() * static_cast<float>(i) / static_cast<float>(lod);
            float const cosAngle = std::cos(angle);
            float const sinAngle = std::sin(angle);

            vertices.emplace_back(
                glm::vec3{cosAngle * circle.radius, sinAngle * circle.radius, 0.0F},
                glm::vec2{(cosAngle + 1.0F) * 0.5F, (sinAngle + 1.0F) * 0.5F},
                glm::vec3{0.0F, 0.0F, -1.0F});

            if(type == Mesh::Definition::FillTriangles)
            {
                indices.push_back(0);
            }
            indices.push_back(ringOffset + i);
            indices.push_back(ringOffset + ((i + 1) % lod));
        }

        translatePositions(glm::vec3{circle.origin, 0});
    }

    MeshData::MeshData(const Plane& plane, FillType type, float scale) noexcept
    {
        setupBasicRectangle();

        if(type == Mesh::Definition::FillOutline)
        {
            convertQuadIndicesToLine();
        }

        scalePositions(glm::vec3(scale));

        *this *= plane.getTransform();
    }

    MeshData::MeshData(const Frustum& frust, FillType type) noexcept
    {
        vertices = {
            {.position = frust.getCorner(Frustum::CornerType::FarTopRight), .texCoord = {0, 0}},
            {.position = frust.getCorner(Frustum::CornerType::FarTopLeft), .texCoord = {1, 0}},
            {.position = frust.getCorner(Frustum::CornerType::FarBottomLeft), .texCoord = {1, 1}},
            {.position = frust.getCorner(Frustum::CornerType::FarBottomRight), .texCoord = {0, 1}},
            {.position = frust.getCorner(Frustum::CornerType::NearTopRight), .texCoord = {0, 0}},
            {.position = frust.getCorner(Frustum::CornerType::NearBottomRight), .texCoord = {1, 0}},
            {.position = frust.getCorner(Frustum::CornerType::NearBottomLeft), .texCoord = {1, 1}},
            {.position = frust.getCorner(Frustum::CornerType::NearTopLeft), .texCoord = {0, 1}},
            {.position = frust.getCorner(Frustum::CornerType::FarTopRight), .texCoord = {0, 0}},
            {.position = frust.getCorner(Frustum::CornerType::NearTopRight), .texCoord = {1, 0}},
            {.position = frust.getCorner(Frustum::CornerType::NearTopLeft), .texCoord = {1, 1}},
            {.position = frust.getCorner(Frustum::CornerType::FarTopLeft), .texCoord = {0, 1}},
            {.position = frust.getCorner(Frustum::CornerType::FarBottomRight), .texCoord = {0, 0}},
            {.position = frust.getCorner(Frustum::CornerType::FarBottomLeft), .texCoord = {1, 0}},
            {.position = frust.getCorner(Frustum::CornerType::NearBottomLeft), .texCoord = {1, 1}},
            {.position = frust.getCorner(Frustum::CornerType::NearBottomRight), .texCoord = {0, 1}},
            {.position = frust.getCorner(Frustum::CornerType::FarTopRight), .texCoord = {0, 0}},
            {.position = frust.getCorner(Frustum::CornerType::FarBottomRight), .texCoord = {1, 0}},
            {.position = frust.getCorner(Frustum::CornerType::NearBottomRight), .texCoord = {1, 1}},
            {.position = frust.getCorner(Frustum::CornerType::NearTopRight), .texCoord = {0, 1}},
            {.position = frust.getCorner(Frustum::CornerType::FarTopLeft), .texCoord = {0, 0}},
            {.position = frust.getCorner(Frustum::CornerType::NearTopLeft), .texCoord = {1, 0}},
            {.position = frust.getCorner(Frustum::CornerType::NearBottomLeft), .texCoord = {1, 1}},
            {.position = frust.getCorner(Frustum::CornerType::FarBottomLeft), .texCoord = {0, 1}},
        };

        indices = _cuboidTriangleIndices;

        if(type == Mesh::Definition::FillOutline)
        {
            convertQuadIndicesToLine();
        }
        else
        {
            calcNormals();
            calcTangents();
        }
    }

    MeshData& MeshData::convertQuadIndicesToLine() noexcept
    {
        std::vector<Index> v(indices);
        indices.clear();
        indices.reserve(v.size() * 8 / 6);
        for(size_t i = 0; i + 5 < v.size(); i += 6)
        {
            indices.push_back(v[i]);
            indices.push_back(v[i + 5]);
            indices.push_back(v[i + 5]);
            indices.push_back(v[i + 1]);
            indices.push_back(v[i + 1]);
            indices.push_back(v[i + 2]);
            indices.push_back(v[i + 2]);
            indices.push_back(v[i]);
        }

        // 0, 2, 1, 2, 0, 3,

        return *this;
    }

    MeshData& MeshData::subdivide(size_t amount) noexcept
    {
        vertices.reserve(vertices.size() * (3 + amount) / 3);
        indices.reserve(indices.size() * (1 + amount));
        for(size_t i = 0; i < amount; ++i)
        {
            auto const size = indices.size() / 3;
            for(auto j = 0; std::cmp_less(j, size); ++j)
            {
                doSubdivide(j, 0.F);
            }
        }
        return *this;
    }

    size_t MeshData::subdivideDensity(float maxDistance) noexcept
    {
        float const maxv = -bx::kFloatInfinity;
        bool found = true;
        size_t count = 0;
        while(found)
        {
            found = false;
            for(auto i = 0; i < indices.size() / 3; ++i)
            {
                if(doSubdivide(i, maxDistance))
                {
                    found = true;
                    ++count;
                    break;
                }
            }
        }
        return count;
    }

    bool MeshData::doSubdivide(size_t i, float maxDistance) noexcept
    {
        i *= 3;
        const Index i1 = indices[i];
        const Index i2 = indices[i + 1];
        const Index i3 = indices[i + 2];
        const Index i4 = vertices.size();
        const Vertex v1 = vertices[i1];
        const Vertex v2 = vertices[i2];
        const Vertex v3 = vertices[i3];

        auto const d = glm::vec3(
            glm::distance(v2.position, v1.position),
            glm::distance(v3.position, v2.position),
            glm::distance(v1.position, v3.position));
        auto const maxd = glm::compMax(d);
        if(maxd < maxDistance)
        {
            return false;
        }

        auto& v4 = vertices.emplace_back();
        if(maxd == d.x)
        {
            v4 = mix(v1, v2, 0.5F);
            indices[i + 1] = i4;
            indices.push_back(i4);
            indices.push_back(i2);
            indices.push_back(i3);
        }
        else if(maxd == d.y)
        {
            v4 = mix(v2, v3, 0.5F);
            indices[i + 2] = i4;
            indices.push_back(i1);
            indices.push_back(i4);
            indices.push_back(i3);
        }
        else if(maxd == d.z)
        {
            v4 = mix(v3, v1, 0.5F);
            indices[i + 2] = i4;
            indices.push_back(i4);
            indices.push_back(i2);
            indices.push_back(i3);
        }

        return true;
    }

    MeshData::Vertex MeshData::mix(const Vertex& v1, const Vertex& v2, float f) noexcept
    {
        return {
            .position = glm::mix(v1.position, v2.position, f),
            .texCoord = glm::mix(v1.texCoord, v2.texCoord, f),
            .normal = glm::normalize(glm::mix(v1.normal, v2.normal, f)),
            .tangent = glm::normalize(glm::mix(v1.tangent, v2.tangent, f)),
            .color = glm::mix(v1.color, v2.color, f),
        };
    }

    MeshData::MeshData(const Sphere& sphere, unsigned int lod, FillType type) noexcept
    {
        if(type != Mesh::Definition::FillOutline)
        {
            *this = MeshData{Capsule{0.F, sphere.radius, sphere.origin}, lod};
            return;
        }
        lod = std::max(lod, 3U);
        float const angleFactor = glm::two_pi<float>() / static_cast<float>(lod);
        auto const addRing = [this, &sphere, lod, angleFactor](const glm::mat3& basis, float scale, float offset)
        {
            auto const ringStart = static_cast<Index>(vertices.size());
            for(unsigned int i = 0; i < lod; ++i)
            {
                float const angle = angleFactor * static_cast<float>(i);
                auto const normal = basis * glm::vec3{std::cos(angle) * scale, offset, std::sin(angle) * scale};
                vertices.push_back({
                    .position = sphere.origin + (normal * sphere.radius),
                    .normal = normal,
                });
                indices.push_back(ringStart + i);
                indices.push_back(ringStart + ((i + 1) % lod));
            }
        };

        // latitude rings around the Y axis, the equator included
        static constexpr unsigned int latitudeRings = 5;
        for(unsigned int i = 0; i < latitudeRings; ++i)
        {
            float const lat = glm::pi<float>() * ((static_cast<float>(i + 1) / static_cast<float>(latitudeRings + 1)) - 0.5F);
            addRing(glm::mat3{1.F}, std::cos(lat), std::sin(lat));
        }
        // meridian circles through the poles
        static constexpr unsigned int meridians = 3;
        for(unsigned int i = 0; i < meridians; ++i)
        {
            float const rot = glm::pi<float>() * static_cast<float>(i) / static_cast<float>(meridians);
            auto const basis = glm::mat3{glm::rotate(glm::mat4{1.F}, rot, glm::vec3{0, 1, 0})};
            // swap Y and Z so the ring lies in the XY plane before rotating around Y
            addRing(basis * glm::mat3{1, 0, 0, 0, 0, 1, 0, 1, 0}, 1.F, 0.F);
        }
    }

    MeshData::MeshData(const Capsule& capsule, unsigned int lod) noexcept
    {
        unsigned int const radialSegments = std::max(lod, 3U);
        unsigned int const capSegments = radialSegments;
        auto const halfLength = capsule.cylinderHeight * 0.5F;
        auto const radius = capsule.radius;

        auto const profileLength = capsule.cylinderHeight + (glm::pi<float>() * radius);
        auto const capFraction = profileLength > 0.F ? (glm::half_pi<float>() * radius) / profileLength : 0.25F;

        auto const calcCapVertices = [this, capSegments, radialSegments, halfLength, radius, capFraction](bool topCap)
        {
            int const baseIndex = static_cast<int>(vertices.size());
            float const f = topCap ? 1.F : -1.F;
            for(int i = 0; std::cmp_less_equal(i, capSegments); ++i)
            {
                float const v = static_cast<float>(i) / static_cast<float>(capSegments);
                float const theta = v * glm::half_pi<float>();
                float const sinTheta = glm::sin(theta);
                float const cosTheta = glm::cos(theta);
                float const texV = topCap ? 1.F - capFraction + (v * capFraction) : (1.F - v) * capFraction;

                for(int j = 0; std::cmp_less_equal(j, radialSegments); ++j)
                {
                    float u = static_cast<float>(j) / static_cast<float>(radialSegments);
                    if(!topCap)
                    {
                        u = 1.F - u;
                    }
                    float const phi = u * glm::two_pi<float>();
                    float const sinPhi = glm::sin(phi);
                    float const cosPhi = glm::cos(phi);

                    auto const normPos = glm::vec3(
                        cosPhi * cosTheta,
                        f * sinTheta,
                        sinPhi * cosTheta);

                    auto const tangent = f * glm::vec3(-sinPhi, 0, cosPhi);
                    vertices.emplace_back(
                        (normPos * radius) + glm::vec3(0, f * halfLength, 0),
                        glm::vec2(u, texV),
                        normPos,
                        tangent);

                    if(std::cmp_less(j, radialSegments) && std::cmp_less(i, capSegments))
                    {
                        int current = baseIndex + (i * (radialSegments + 1)) + j;
                        int next = current + radialSegments + 1;

                        indices.push_back(current);
                        indices.push_back(current + 1);
                        indices.push_back(next);

                        if(std::cmp_less(i + 1, capSegments))
                        {
                            indices.push_back(current + 1);
                            indices.push_back(next + 1);
                            indices.push_back(next);
                        }
                    }
                }
            }
        };

        calcCapVertices(true);
        calcCapVertices(false);

        int const baseIndex = static_cast<int>(vertices.size());
        for(int i = 0; i < 2; ++i)
        {
            auto const v = static_cast<float>(i);
            float const y = ((v * 2.F) - 1.F) * halfLength;
            float const texV = capFraction + (v * (1.F - (2.F * capFraction)));

            for(int j = 0; std::cmp_less_equal(j, radialSegments); ++j)
            {
                float const u = static_cast<float>(j) / static_cast<float>(radialSegments);
                float const phi = u * glm::two_pi<float>();
                float const sinPhi = glm::sin(phi);
                float const cosPhi = glm::cos(phi);

                vertices.emplace_back(
                    glm::vec3(cosPhi * radius, y, sinPhi * radius),
                    glm::vec2(u, texV),
                    glm::vec3(cosPhi, 0, sinPhi),
                    glm::vec3(-sinPhi, 0, cosPhi));

                if(std::cmp_less(j, radialSegments) && i == 0)
                {
                    int current = baseIndex + j;
                    int next = current + radialSegments + 1;

                    indices.push_back(current);
                    indices.push_back(current + 1);
                    indices.push_back(next);

                    indices.push_back(current + 1);
                    indices.push_back(next + 1);
                    indices.push_back(next);
                }
            }
        }

        translatePositions(capsule.origin);
    }

    MeshData::MeshData(const Ray& ray) noexcept
        : MeshData(ray.toLine(), Mesh::Definition::Arrow)
    {
    }

    MeshData::MeshData(const Line& line, LineType type) noexcept
    {
        if(type == Mesh::Definition::Line)
        {
            vertices.emplace_back(line.points[0], glm::vec2{0, 0});
            vertices.emplace_back(line.points[1], glm::vec2{1, 1});
            return;
        }

        if(type == Mesh::Definition::Arrow)
        {
            *this = MeshData{Cone{0.2F, 0.05F, glm::vec3{0.F, 1.F, 0.F}}};
            *this += MeshData{Cylinder{1.F, 0.01F, glm::vec3{0.F, 0.5F, 0.F}}};
            glm::mat4 trans{1};
            trans = glm::rotate(trans, glm::radians(90.0F), glm::vec3{1, 0, 0});
            trans = line.getTransform() * trans;
            *this *= trans;
            return;
        }

        if(type == Mesh::Definition::Bone)
        {
            static const float kInter = .2f;

            static const std::vector<glm::vec3> pos = {
                {0.F, 0.F, 1.F},
                {.1f, .1f, kInter},
                {-.1f, .1f, kInter},
                {-.1f, -.1f, kInter},
                {.1f, -.1f, kInter},
                {0.F, 0.F, 0.F},
            };

            static const std::vector<glm::vec2> tex = {
                {0.F, 0.F},
                {.1f, .1f},
                {.1f, -.1f},
                {-.1f, -.1f},
                {-.1f, .1f},
                {0.F, 0.F},
            };
            vertices = {
                {
                    {.position = pos[0], .texCoord = tex[0]},
                    {.position = pos[1], .texCoord = tex[1]},
                    {.position = pos[2], .texCoord = tex[1]},
                    {.position = pos[5], .texCoord = tex[0]},
                    {.position = pos[2], .texCoord = tex[2]},
                    {.position = pos[1], .texCoord = tex[2]},
                    {.position = pos[0], .texCoord = tex[0]},
                    {.position = pos[2], .texCoord = tex[3]},
                    {.position = pos[3], .texCoord = tex[3]},
                    {.position = pos[5], .texCoord = tex[0]},
                    {.position = pos[3], .texCoord = tex[4]},
                    {.position = pos[2], .texCoord = tex[4]},
                    {.position = pos[0], .texCoord = tex[2]},
                    {.position = pos[3], .texCoord = tex[2]},
                    {.position = pos[4], .texCoord = tex[5]},
                    {.position = pos[5], .texCoord = tex[3]},
                    {.position = pos[4], .texCoord = tex[3]},
                    {.position = pos[3], .texCoord = tex[5]},
                    {.position = pos[0], .texCoord = tex[4]},
                    {.position = pos[4], .texCoord = tex[4]},
                    {.position = pos[1], .texCoord = tex[5]},
                    {.position = pos[5], .texCoord = tex[1]},
                    {.position = pos[1], .texCoord = tex[1]},
                    {.position = pos[4], .texCoord = tex[5]},
                }};

            *this *= line.getTransform();
            calcNormals();
            calcTangents();
        }
    }

    MeshData::MeshData(const Triangle& tri) noexcept
    {
        auto n = tri.getNormal();
        if(glm::length2(n) > 0.F)
        {
            n = glm::normalize(n);
        }
        vertices = {
            {
                {.position = tri.vertices[0], .texCoord = {0, 0}, .normal = n},
                {.position = tri.vertices[1], .texCoord = {1, 0}, .normal = n},
                {.position = tri.vertices[2], .texCoord = {1, 1}, .normal = n},
            }};
        calcTangents();
    }

    MeshData::MeshData(const Polygon& poly) noexcept
    {
        for(const auto& tri : poly.triangles)
        {
            *this += MeshData(tri);
        }
        *this *= glm::translate(glm::mat4(1), poly.origin);
    }

    MeshData::MeshData(const Grid& grid) noexcept
    {
        auto dx = grid.getAlong();
        auto dy = glm::cross(dx, grid.normal);
        dx *= grid.separation.x;
        dy *= grid.separation.y;
        auto const amount = glm::vec2{grid.amount} * 0.5F;
        vertices.reserve(2 * (static_cast<size_t>(grid.amount.x) + grid.amount.y));

        auto const addVertex = [&](float x, float y)
        {
            auto const p = grid.origin + (dx * x) + (dy * y);
            vertices.emplace_back(p, glm::vec2{x, y}, grid.normal);
        };

        for(float x = -amount.x; x <= amount.x; ++x)
        {
            auto i = vertices.size();
            addVertex(x, -amount.y);
            addVertex(x, +amount.y);
            indices.push_back(i);
            indices.push_back(i + 1);
        }
        for(float y = -amount.y; y <= amount.y; ++y)
        {
            auto i = vertices.size();
            addVertex(-amount.x, y);
            addVertex(amount.x, y);
            indices.push_back(i);
            indices.push_back(i + 1);
        }
    }

    MeshData::MeshData(const Cone& cone, unsigned int lod, FillType type) noexcept
    {
        lod = std::max(lod, 3U);
        float const angleFactor = 2.0F * glm::pi<float>() / static_cast<float>(lod);
        float const halfHeight = cone.height * 0.5F;

        if(type == Mesh::Definition::FillOutline)
        {
            for(unsigned int i = 0; i < lod; ++i)
            {
                float const angle = angleFactor * static_cast<float>(i);
                vertices.push_back({
                    .position = glm::vec3{cone.radius * std::cos(angle), -halfHeight, cone.radius * std::sin(angle)},
                    .normal = glm::vec3{0.0F, -1.0F, 0.0F},
                });
                indices.push_back(i);
                indices.push_back((i + 1) % lod);
            }
            auto const apexIndex = static_cast<Index>(vertices.size());
            vertices.push_back({
                .position = glm::vec3{0.0F, halfHeight, 0.0F},
                .normal = glm::vec3{0.0F, 1.0F, 0.0F},
            });
            auto const spokeStep = std::max(lod / 4U, 1U);
            for(unsigned int i = 0; i < lod; i += spokeStep)
            {
                indices.push_back(apexIndex);
                indices.push_back(i);
            }
            return;
        }

        vertices.reserve((lod * 3) + 2);
        indices.reserve(lod * 6);

        auto const sideNormal = [&cone](float angle)
        {
            return glm::normalize(glm::vec3{std::cos(angle) * cone.height, cone.radius, std::sin(angle) * cone.height});
        };

        Index const ringStart = static_cast<Index>(vertices.size());
        for(unsigned int i = 0; i <= lod; ++i)
        {
            float const angle = angleFactor * static_cast<float>(i);
            vertices.push_back({
                .position = glm::vec3{cone.radius * std::cos(angle), -halfHeight, cone.radius * std::sin(angle)},
                .texCoord = glm::vec2{static_cast<float>(i) / static_cast<float>(lod), 0.0F},
                .normal = sideNormal(angle),
            });
        }

        for(unsigned int i = 0; i < lod; ++i)
        {
            float const angle = angleFactor * (static_cast<float>(i) + 0.5F);
            auto const apexIndex = static_cast<Index>(vertices.size());
            vertices.push_back({
                .position = glm::vec3{0.0F, halfHeight, 0.0F},
                .texCoord = glm::vec2{(static_cast<float>(i) + 0.5F) / static_cast<float>(lod), 1.0F},
                .normal = sideNormal(angle),
            });

            indices.push_back(apexIndex);
            indices.push_back(ringStart + i);
            indices.push_back(ringStart + i + 1);
        }

        glm::vec3 const baseNormal{0.0F, -1.0F, 0.0F};
        auto const baseCenterIndex = static_cast<Index>(vertices.size());
        vertices.push_back({
            .position = glm::vec3{0.0F, -halfHeight, 0.0F},
            .texCoord = glm::vec2{0.5F, 0.5F},
            .normal = baseNormal,
        });

        auto const baseStart = static_cast<Index>(vertices.size());
        for(unsigned int i = 0; i < lod; ++i)
        {
            float const angle = angleFactor * static_cast<float>(i);
            vertices.push_back({
                .position = vertices[ringStart + i].position,
                .texCoord = glm::vec2{(std::cos(angle) * 0.5F) + 0.5F, (std::sin(angle) * 0.5F) + 0.5F},
                .normal = baseNormal,
            });

            indices.push_back(baseCenterIndex);
            indices.push_back(baseStart + ((i + 1) % lod));
            indices.push_back(baseStart + i);
        }

        translatePositions(cone.origin);
        calcTangents();
    }

    MeshData::MeshData(const Cylinder& cylinder, unsigned int lod) noexcept
    {
        lod = std::max(lod, 3U);
        float const halfH = cylinder.height * 0.5F;
        float const angleFactor = 2.0F * glm::pi<float>() / static_cast<float>(lod);

        vertices.reserve(((lod + 1) * 2) + ((lod + 1) * 2));
        indices.reserve(lod * 12);

        for(unsigned int i = 0; i <= lod; ++i)
        {
            float const u = static_cast<float>(i) / static_cast<float>(lod);
            float const angle = angleFactor * static_cast<float>(i);

            float const nx = std::cos(angle);
            float const nz = std::sin(angle);

            vertices.emplace_back(
                glm::vec3{cylinder.radius * nx, -halfH, cylinder.radius * nz},
                glm::vec2{u, 0.0F},
                glm::vec3{nx, 0.0F, nz});

            vertices.emplace_back(
                glm::vec3{cylinder.radius * nx, halfH, cylinder.radius * nz},
                glm::vec2{u, 1.0F},
                glm::vec3{nx, 0.0F, nz});
            if(i == lod)
            {
                break;
            }

            Index const i0 = i * 2;
            Index const i1 = i0 + 1;
            Index const i2 = i0 + 2;
            Index const i3 = i0 + 3;

            indices.push_back(i0);
            indices.push_back(i2);
            indices.push_back(i1);

            indices.push_back(i1);
            indices.push_back(i2);
            indices.push_back(i3);
        }

        auto const addCap = [this, lod, halfH, angleFactor, &cylinder](bool top)
        {
            float const y = top ? halfH : -halfH;
            glm::vec3 const normal{0.0F, top ? 1.0F : -1.0F, 0.0F};
            auto const centerIndex = static_cast<Index>(vertices.size());
            vertices.emplace_back(glm::vec3{0.0F, y, 0.0F}, glm::vec2{0.5F, 0.5F}, normal);
            auto const ringStart = static_cast<Index>(vertices.size());
            for(unsigned int i = 0; i < lod; ++i)
            {
                float const angle = angleFactor * static_cast<float>(i);
                float const cosAngle = std::cos(angle);
                float const sinAngle = std::sin(angle);
                vertices.emplace_back(
                    glm::vec3{cylinder.radius * cosAngle, y, cylinder.radius * sinAngle},
                    glm::vec2{(cosAngle * 0.5F) + 0.5F, (sinAngle * 0.5F) + 0.5F},
                    normal);

                Index const current = ringStart + i;
                Index const next = ringStart + ((i + 1) % lod);
                indices.push_back(centerIndex);
                indices.push_back(top ? current : next);
                indices.push_back(top ? next : current);
            }
        };
        addCap(false);
        addCap(true);

        translatePositions(cylinder.origin);
        calcTangents();
    }

    MeshData::MeshData(const Definition& def) noexcept
    {
        if(def.has_sphere())
        {
            *this = {def.sphere()};
        }
        else if(def.has_cube())
        {
            *this = {def.cube()};
        }
        else if(def.has_capsule())
        {
            *this = {def.capsule()};
        }
        else if(def.has_rectangle())
        {
            *this = {def.rectangle()};
        }
        else if(def.has_cone())
        {
            *this = {def.cone()};
        }
        else if(def.has_cylinder())
        {
            *this = {def.cylinder()};
        }
        else if(def.has_data())
        {
            *this = {def.data()};
        }
        _name = def.name();
    }

    MeshData::MeshData(const DataDefinition& def) noexcept
        : indices{std::ranges::to<decltype(indices)>(def.indices())}
    {
        std::unordered_map<size_t, std::vector<MeshDataWeight>> weightsByVertex;

        size_t boneIndex = 0;
        for(const auto& bone : def.bones())
        {
            for(const auto& weight : bone.weights())
            {
                auto const v = weight.value();
                if(v <= 0.F)
                {
                    continue;
                }

                auto i = weight.vertex_id();
                weightsByVertex[i].push_back(MeshDataWeight{
                    .boneIndex = boneIndex,
                    .value = v,
                });
            }
            ++boneIndex;
        }

        vertices.reserve(def.vertices_size());
        size_t vertexIndex = 0;
        bool hasNormals = true;
        bool hasTangents = true;
        bool hasBitangents = true;
        for(const auto& v : def.vertices())
        {
            auto const itr = weightsByVertex.find(vertexIndex);
            std::vector<MeshDataWeight> weights;
            if(itr != weightsByVertex.end())
            {
                weights = std::move(itr->second);
            }

            if(!v.has_normal())
            {
                hasNormals = false;
            }
            if(!v.has_tangent())
            {
                hasTangents = false;
            }
            if(!v.has_bitangent())
            {
                hasBitangents = false;
            }

            vertices.push_back({
                .position = convert<glm::vec3>(v.position()),
                .texCoord = convert<glm::vec2>(v.tex_coord()),
                .normal = convert<glm::vec3>(v.normal()),
                .tangent = convert<glm::vec3>(v.tangent()),
                .bitangent = convert<glm::vec3>(v.bitangent()),
                .color = convert<Color>(v.color()),
                .weights = std::move(weights),
            });

            ++vertexIndex;
        }
        if(!hasNormals)
        {
            calcNormals();
        }
        if(!hasTangents)
        {
            calcTangents();
        }
        else if(!hasBitangents)
        {
            for(auto& vertex : vertices)
            {
                vertex.bitangent = glm::cross(vertex.normal, vertex.tangent);
            }
        }
    }

    MeshData::MeshData(const CubeDefinition& def) noexcept
        : MeshData(convert<Cube>(def.shape()), def.type())
    {
    }

    MeshData::MeshData(const SphereDefinition& def) noexcept
        : MeshData(convert<Sphere>(def.shape()), def.lod())
    {
    }

    MeshData::MeshData(const CapsuleDefinition& def) noexcept
        : MeshData(convert<Capsule>(def.shape()), def.lod())
    {
    }

    MeshData::MeshData(const RectangleDefinition& def) noexcept
        : MeshData(convert<Rectangle>(def.shape()), def.type())
    {
    }

    MeshData::MeshData(const ConeDefinition& def) noexcept
        : MeshData(convert<Cone>(def.shape()), def.lod())
    {
    }

    MeshData::MeshData(const CylinderDefinition& def) noexcept
        : MeshData(convert<Cylinder>(def.shape()), def.lod())
    {
    }

    MeshData MeshData::operator+(const MeshData& other) const noexcept
    {
        MeshData r{*this};
        r += other;
        return r;
    }

    void MeshData::doCreateIndices(std::vector<Index>& indices, size_t size) noexcept
    {
        indices.reserve(size);
        for(size_t i = 0; i < size; ++i)
        {
            indices.push_back(i);
        }
    }

    MeshData& MeshData::createIndices() noexcept
    {
        doCreateIndices(indices, vertices.size());
        return *this;
    }

    MeshData& MeshData::operator+=(const MeshData& other) noexcept
    {
        auto const offset = vertices.size();
        auto otherIndices = other.indices;
        if(indices.empty() && !otherIndices.empty())
        {
            createIndices();
        }
        if(!indices.empty() && otherIndices.empty())
        {
            doCreateIndices(otherIndices, other.vertices.size());
        }
        indices.reserve(indices.size() + otherIndices.size());
        for(auto const& idx : otherIndices)
        {
            indices.push_back(offset + idx);
        }
        vertices.reserve(vertices.size() + other.vertices.size());
        vertices.insert(vertices.end(), other.vertices.begin(), other.vertices.end());

        return *this;
    }

    MeshData& MeshData::operator*=(const glm::mat4& trans) noexcept
    {
        glm::mat3 const dirTrans{trans};
        glm::mat3 const normalTrans = glm::determinant(dirTrans) != 0.F ? glm::inverseTranspose(dirTrans) : dirTrans;
        auto const transformDirection = [](const glm::mat3& mtx, const glm::vec3& dir) -> glm::vec3
        {
            if(glm::length2(dir) == 0.F)
            {
                return dir;
            }
            return glm::normalize(mtx * dir);
        };
        for(auto& vertex : vertices)
        {
            vertex.position = trans * glm::vec4(vertex.position, 1.F);
            vertex.normal = transformDirection(normalTrans, vertex.normal);
            vertex.tangent = transformDirection(dirTrans, vertex.tangent);
            vertex.bitangent = transformDirection(dirTrans, vertex.bitangent);
        }
        return *this;
    }

    MeshData& MeshData::operator*=(const Color& color) noexcept
    {
        auto const ncolor = Colors::normalize(color);
        for(auto& vertex : vertices)
        {
            vertex.color = glm::vec4(vertex.color) * ncolor;
        }
        return *this;
    }

    MeshData& MeshData::scalePositions(const glm::vec3& scale) noexcept
    {
        for(auto& vertex : vertices)
        {
            vertex.position *= scale;
        }
        return *this;
    }

    MeshData& MeshData::translatePositions(const glm::vec3& pos) noexcept
    {
        for(auto& vertex : vertices)
        {
            vertex.position += pos;
        }
        return *this;
    }

    MeshData& MeshData::scaleTexCoords(const glm::vec2& scale) noexcept
    {
        for(auto& vertex : vertices)
        {
            vertex.texCoord *= scale;
        }
        return *this;
    }
    MeshData& MeshData::translateTexCoords(const glm::vec2& pos) noexcept
    {
        for(auto& vertex : vertices)
        {
            vertex.texCoord += pos;
        }
        return *this;
    }

    MeshData& MeshData::setColor(const Color& color) noexcept
    {
        for(auto& vertex : vertices)
        {
            vertex.color = color;
        }
        return *this;
    }

    MeshData& MeshData::shiftIndices(Index offset) noexcept
    {
        for(auto& idx : indices)
        {
            idx += offset;
        }
        return *this;
    }

    MeshData& MeshData::calcTangents() noexcept
    {
        auto const vertCount = vertices.size();
        auto const idxCount = indices.empty() ? vertCount : indices.size();

        std::vector<float> positions(vertCount * 3);
        std::vector<float> normals(vertCount * 3);
        std::vector<float> uvs(vertCount * 2);
        for(size_t i = 0; i < vertCount; ++i)
        {
            auto const& v = vertices[i];
            positions[(i * 3) + 0] = v.position.x;
            positions[(i * 3) + 1] = v.position.y;
            positions[(i * 3) + 2] = v.position.z;
            normals[(i * 3) + 0] = v.normal.x;
            normals[(i * 3) + 1] = v.normal.y;
            normals[(i * 3) + 2] = v.normal.z;
            uvs[(i * 2) + 0] = v.texCoord.x;
            uvs[(i * 2) + 1] = v.texCoord.y;
        }

        std::vector<float> tangents(idxCount * 4);
        meshopt_generateTangents(
            tangents.data(),
            indices.empty() ? nullptr : indices.data(), idxCount,
            positions.data(), vertCount, sizeof(float) * 3,
            normals.data(), sizeof(float) * 3,
            uvs.data(), sizeof(float) * 2,
            0);

        std::vector<glm::vec3> tangentSums(vertCount, glm::vec3{0.F});
        std::vector<float> signs(vertCount, 1.F);
        for(size_t i = 0; i < idxCount; ++i)
        {
            auto const vertIdx = indices.empty() ? i : static_cast<size_t>(indices[i]);
            tangentSums[vertIdx] += glm::vec3(tangents[(i * 4) + 0], tangents[(i * 4) + 1], tangents[(i * 4) + 2]);
            signs[vertIdx] = tangents[(i * 4) + 3];
        }

        for(size_t i = 0; i < vertCount; ++i)
        {
            if(glm::length2(tangentSums[i]) == 0.F)
            {
                continue;
            }
            auto& vert = vertices[i];
            vert.tangent = glm::normalize(tangentSums[i]);
            vert.bitangent = glm::cross(vert.normal, vert.tangent) * signs[i];
        }

        return *this;
    }

    MeshData& MeshData::calcNormals() noexcept
    {
        for(auto& vertex : vertices)
        {
            vertex.normal = glm::vec3{0.F};
        }
        for(auto const& face : getFaces())
        {
            auto& vert1 = vertices[face[0]];
            auto& vert2 = vertices[face[1]];
            auto& vert3 = vertices[face[2]];
            auto const edge1 = vert2.position - vert1.position;
            auto const edge2 = vert3.position - vert1.position;

            auto const normal = glm::cross(edge1, edge2);

            vert1.normal += normal;
            vert2.normal += normal;
            vert3.normal += normal;
        }
        for(auto& vertex : vertices)
        {
            vertex.normal = glm::length2(vertex.normal) > 0.F ? glm::normalize(vertex.normal) : glm::vec3{0.F, 1.F, 0.F};
        }
        return *this;
    }

    std::vector<MeshData::Face> MeshData::getFaces() const noexcept
    {
        std::vector<Face> faces;
        if(indices.empty())
        {
            faces.reserve(vertices.size() / 3);
            for(size_t i = 0; i + 2 < vertices.size(); i += 3)
            {
                faces.push_back({static_cast<Index>(i), static_cast<Index>(i + 1), static_cast<Index>(i + 2)});
            }
        }
        else
        {
            faces.reserve(indices.size() / 3);
            for(size_t i = 0; i + 2 < indices.size(); i += 3)
            {
                Face face = {indices[i], indices[i + 1], indices[i + 2]};
                faces.push_back(std::move(face));
            }
        }

        return faces;
    }

    BoundingBox MeshData::getBounds() const noexcept
    {
        BoundingBox bb;

        if(indices.empty())
        {
            if(!vertices.empty())
            {
                bb.min = vertices[0].position;
                bb.max = bb.min;
            }
            for(const auto& vert : vertices)
            {
                bb.expandToPosition(vert.position);
            }
        }
        else
        {
            bb.min = vertices[indices[0]].position;
            bb.max = bb.min;

            for(const auto& idx : indices)
            {
                const auto& vert = vertices[idx];
                bb.expandToPosition(vert.position);
            }
        }

        return bb;
    }

} // namespace darmok
