#pragma once

#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/protobuf/scene.pb.h>

namespace darmok
{
    class IComponentLoadContext;

    class DARMOK_EXPORT Prefab final
    {
      public:
        Prefab(std::string scenePath = {}) noexcept;

        using Definition = protobuf::Prefab;

        expected<void, std::string> load(const Definition& def, IComponentLoadContext& ctxt) noexcept;
        static Definition createDefinition() noexcept;

      private:
        std::string _scenePath;
    };
} // namespace darmok