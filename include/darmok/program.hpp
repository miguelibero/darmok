#pragma once

#include <darmok/collection.hpp>
#include <darmok/data.hpp>
#include <darmok/export.h>
#include <darmok/handle.hpp>
#include <darmok/loader.hpp>
#include <darmok/program_core.hpp>
#include <darmok/varying.hpp>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include <bgfx/bgfx.h>
#include <bx/bx.h>

namespace darmok
{
    class IProgramLoader;
    class IProgramDefinitionLoader;

    class DARMOK_EXPORT ProgramHandle final : public BaseBgfxHandle<bgfx::ProgramHandle>
    {
        using BaseBgfxHandle::BaseBgfxHandle;
    };

    class DARMOK_EXPORT ShaderHandle final : public BaseBgfxHandle<bgfx::ShaderHandle>
    {
        using BaseBgfxHandle::BaseBgfxHandle;
    };

    class DARMOK_EXPORT ProgramOwnedHandle final : public BaseBgfxOwnedHandle<bgfx::ProgramHandle, ProgramHandle>
    {
        using BaseBgfxOwnedHandle::BaseBgfxOwnedHandle;
    };

    class DARMOK_EXPORT ShaderOwnedHandle final : public BaseBgfxOwnedHandle<bgfx::ShaderHandle, ShaderHandle>
    {
        using BaseBgfxOwnedHandle::BaseBgfxOwnedHandle;
    };

    class DARMOK_EXPORT Program final : public std::enable_shared_from_this<Program>
    {
      public:
        using Defines = ProgramDefines;
        using ShaderHandles = std::unordered_map<Defines, ShaderOwnedHandle>;
        using ProgramHandles = std::unordered_map<Defines, ProgramOwnedHandle>;
        using Definition = protobuf::Program;
        using Source = protobuf::ProgramSource;
        using Standard = protobuf::StandardProgram;

        struct Handles final
        {
            ShaderHandles vertexHandles;
            ShaderHandles fragmentHandles;
            ProgramHandles programHandles;
        };

        Program(bgfx::VertexLayout layout, Handles handles) noexcept;
        Program(const Program& other) = delete;
        Program& operator=(const Program& other) = delete;
        Program(Program&& other) = default;
        Program& operator=(Program&& other) = default;

        static expected<Program, std::string> load(const Definition& def) noexcept;

        [[nodiscard]] ProgramHandle getHandle(const Defines& defines = {}) const noexcept;
        [[nodiscard]] const bgfx::VertexLayout& getVertexLayout() const noexcept;

        template <class T>
        [[nodiscard]] static expected<Program, std::string> loadStaticMem(const T& mem) noexcept
        {
            Definition def;
            auto result = protobuf::readStaticMem(def, mem);
            if(!result)
            {
                return unexpected<std::string>{std::move(result).error()};
            }
            return load(def);
        }

        [[nodiscard]] static Source createSource() noexcept;
        [[nodiscard]] static Definition createDefinition() noexcept;

      private:
        static expected<ShaderHandles, std::string> createShaders(const google::protobuf::RepeatedPtrField<protobuf::Shader>& shaders, const std::string& name) noexcept;
        static bgfx::ShaderHandle findBestShader(const Defines& defines, const ShaderHandles& handles) noexcept;
        static expected<bgfx::ProgramHandle, std::string> createHandle(const Defines& defines, bgfx::ShaderHandle vertHandle, bgfx::ShaderHandle fragHandle) noexcept;

        Defines _allDefines;
        ShaderHandles _vertexHandles;
        ShaderHandles _fragmentHandles;
        ProgramHandles _handles;
        bgfx::VertexLayout _vertexLayout;
    };

    class DARMOK_EXPORT StandardProgramLoader final
    {
      public:
        using Type = protobuf::StandardProgram::Type;
        using Definition = protobuf::Program;
        static expected<std::shared_ptr<Program>, std::string> load(Type type) noexcept;
        static expected<std::shared_ptr<Definition>, std::string> loadDefinition(Type type) noexcept;
        static expected<bgfx::VertexLayout, std::string> loadDefaultVertexLayout() noexcept;

        static std::optional<Type> getType(const std::shared_ptr<Program>& prog) noexcept;
        static std::optional<Type> getType(const std::shared_ptr<Definition>& def) noexcept;

      private:
        static std::unordered_map<Type, std::weak_ptr<Definition>> _defCache;
        static std::unordered_map<Type, std::weak_ptr<Program>> _cache;

        static expected<void, std::string> loadDefinition(Definition& def, Type type);
    };

    class DARMOK_EXPORT BX_NO_VTABLE IProgramLoader : public ILoader<Program>
    {
    };
    class DARMOK_EXPORT BX_NO_VTABLE IProgramFromDefinitionLoader : public IFromDefinitionLoader<IProgramLoader, Program::Definition>
    {
    };
    using ProgramLoader = FromDefinitionLoader<IProgramFromDefinitionLoader, IProgramDefinitionLoader>;
} // namespace darmok
