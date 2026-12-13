#pragma once

#include <darmok/collection.hpp>
#include <darmok/data.hpp>
#include <darmok/export.h>
#include <darmok/glm.hpp>
#include <darmok/handle.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/vertex_fwd.hpp>

#include <array>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <bgfx/bgfx.h>
#include <glm/gtc/type_ptr.hpp>

namespace bx
{
    struct AllocatorI;
}

namespace darmok
{
    struct DARMOK_EXPORT VertexBuffer final : public BaseBgfxOwnedHandle<bgfx::VertexBufferHandle>
    {
      public:
        VertexBuffer() = default;
        VertexBuffer(const bgfx::Memory* mem, const bgfx::VertexLayout& layout, uint16_t flags = BGFX_BUFFER_NONE) noexcept;
    };

    struct DARMOK_EXPORT IndexBuffer final : public BaseBgfxOwnedHandle<bgfx::IndexBufferHandle>
    {
      public:
        IndexBuffer() = default;
        IndexBuffer(const bgfx::Memory* mem, uint16_t flags = BGFX_BUFFER_NONE) noexcept;
    };

    struct DARMOK_EXPORT DynamicVertexBuffer final : public BaseBgfxOwnedHandle<bgfx::DynamicVertexBufferHandle>
    {
      public:
        DynamicVertexBuffer() = default;
        DynamicVertexBuffer(uint32_t num, const bgfx::VertexLayout& layout, uint16_t flags = BGFX_BUFFER_NONE) noexcept;
        DynamicVertexBuffer(const bgfx::Memory* mem, const bgfx::VertexLayout& layout, uint16_t flags = BGFX_BUFFER_NONE) noexcept;
    };

    struct DARMOK_EXPORT DynamicIndexBuffer final : public BaseBgfxOwnedHandle<bgfx::DynamicIndexBufferHandle>
    {
      public:
        DynamicIndexBuffer() = default;
        DynamicIndexBuffer(uint32_t num, uint16_t flags = BGFX_BUFFER_NONE) noexcept;
        DynamicIndexBuffer(const bgfx::Memory* mem, uint16_t flags = BGFX_BUFFER_NONE) noexcept;
    };

    struct DARMOK_EXPORT TransientVertexBuffer final
    {
        TransientVertexBuffer() noexcept;
        static expected<TransientVertexBuffer, std::string> create(uint32_t vertNum, const bgfx::VertexLayout& layout) noexcept;
        static expected<TransientVertexBuffer, std::string> create(DataView data, const bgfx::VertexLayout& layout) noexcept;
        [[nodiscard]] const bgfx::TransientVertexBuffer& get() const noexcept;
        [[nodiscard]] uint16_t idx() const noexcept;
        DataView data() noexcept;
        [[nodiscard]] const DataView data() const noexcept;

      private:
        TransientVertexBuffer(bgfx::TransientVertexBuffer bgfx) noexcept;
        bgfx::TransientVertexBuffer _bgfx{};
    };

    struct DARMOK_EXPORT TransientIndexBuffer final
    {
        TransientIndexBuffer() noexcept;
        static expected<TransientIndexBuffer, std::string> create(uint32_t idxNum, bool index32) noexcept;
        static expected<TransientIndexBuffer, std::string> create(DataView data, bool index32) noexcept;
        [[nodiscard]] const bgfx::TransientIndexBuffer& get() const noexcept;
        [[nodiscard]] uint16_t idx() const noexcept;
        DataView data() noexcept;
        [[nodiscard]] const DataView data() const noexcept;

      private:
        TransientIndexBuffer(bgfx::TransientIndexBuffer bgfx) noexcept;
        bgfx::TransientIndexBuffer _bgfx{};
    };

    class DARMOK_EXPORT VertexDataWriter final
    {
      public:
        template <typename T>
        struct Input final
        {
            const T* ptr;
            size_t size; // number of elements
        };

      private:
        template <typename T>
        static void convertInput(bgfx::Attrib::Enum /*attr*/, const Input<T>& input, std::array<float, 4>& finput) noexcept
        {
            size_t idx = 0;
            for(auto& val : finput)
            {
                val = idx < input.size ? static_cast<float>(input.ptr[idx]) : 0.F;
                ++idx;
            }
        }

      public:
        VertexDataWriter(const bgfx::VertexLayout& layout, uint32_t size, OptionalRef<bx::AllocatorI> alloc = nullptr) noexcept;
        void load(Data&& data) noexcept;
        [[nodiscard]] const bgfx::VertexLayout& getLayout() const noexcept;
        [[nodiscard]] uint32_t getSize() const noexcept;

        template <typename Iter, typename Filter>
        VertexDataWriter& write(bgfx::Attrib::Enum attr, Iter begin, Iter end, Filter filter) noexcept
        {
            if(_layout.has(attr) && begin != end)
            {
                for(uint32_t i = 0; i < _size; i++)
                {
                    write(attr, i, filter(begin));
                    if(++begin == end)
                    {
                        break;
                    }
                }
            }
            return *this;
        }

        template <typename T>
        VertexDataWriter& write(bgfx::Attrib::Enum attr, uint32_t index, const Input<T>& input) noexcept
        {
            std::array<float, 4> finput{};
            convertInput(attr, input, finput);
            write(attr, index, finput);
            return *this;
        }

        template <typename T>
        VertexDataWriter& write(bgfx::Attrib::Enum attr, const Input<T>& input, bool overwrite = true) noexcept
        {
            std::array<float, 4> finput{};
            convertInput(attr, input, finput);
            for(uint32_t i = 0; i < _size; i++)
            {
                if(overwrite || !wasWritten(attr, i))
                {
                    write(attr, i, finput, false);
                }
            }
            markAll(attr);
            return *this;
        }

        template <glm::length_t L, typename T, glm::qualifier Q = glm::defaultp>
        static Input<T> getVecInput(const glm::vec<L, T, Q>& input) noexcept
        {
            return {glm::value_ptr(input), static_cast<size_t>(L)};
        }

        template <glm::length_t L, typename T, glm::qualifier Q = glm::defaultp>
        VertexDataWriter& write(bgfx::Attrib::Enum attr, uint32_t index, const glm::vec<L, T, Q>& input) noexcept
        {
            return write(attr, index, getVecInput(input));
        }

        template <glm::length_t L, typename T, glm::qualifier Q = glm::defaultp>
        VertexDataWriter& write(bgfx::Attrib::Enum attr, const glm::vec<L, T, Q>& input, bool overwrite = true) noexcept
        {
            return write(attr, getVecInput(input), overwrite);
        }

        template <int L, typename T, glm::qualifier Q = glm::defaultp>
        VertexDataWriter& write(bgfx::Attrib::Enum attr, const RefCollection<glm::vec<L, T, Q>>& input) noexcept
        {
            return write(attr, input.begin(), input.end(), [](auto& itr)
            {
                return getVecInput(*itr);
            });
        }

        template <int L, typename T, glm::qualifier Q = glm::defaultp>
        VertexDataWriter& write(bgfx::Attrib::Enum attr, const ConstRefCollection<glm::vec<L, T, Q>>& input) noexcept
        {
            return write(attr, input.begin(), input.end(), [](auto& itr)
            {
                return getVecInput(*itr);
            });
        }

        template <int L, typename T, glm::qualifier Q = glm::defaultp>
        VertexDataWriter& write(bgfx::Attrib::Enum attr, const ValCollection<glm::vec<L, T, Q>>& input) noexcept
        {
            if(_layout.has(attr))
            {
                for(auto i = 0; std::cmp_less(i, _size) && i < input.size(); i++)
                {
                    auto elm = input[i];
                    write(attr, i, getVecInput(elm));
                }
            }
            return *this;
        }

        template <int L, typename T, glm::qualifier Q = glm::defaultp>
        VertexDataWriter& write(bgfx::Attrib::Enum attr, const std::vector<glm::vec<L, T, Q>>& input) noexcept
        {
            return write(attr, input.begin(), input.end(), [](auto& itr)
            {
                return getVecInput(*itr);
            });
        }

        [[nodiscard]] bool wasWritten(bgfx::Attrib::Enum attr, uint32_t index) const noexcept;
        [[nodiscard]] bool wasWritten(bgfx::Attrib::Enum attr) const noexcept;

        Data&& finish() noexcept;

      private:
        const bgfx::VertexLayout& _layout;
        uint32_t _size;
        Data _data;
        std::unordered_set<bgfx::Attrib::Enum> _markedAll;
        std::unordered_map<bgfx::Attrib::Enum, std::unordered_set<uint32_t>> _marked;

        void* prepareData() noexcept;
        bool write(bgfx::Attrib::Enum attr, uint32_t index, const std::array<float, 4>& finput, bool mark = true) noexcept;

        void markOne(bgfx::Attrib::Enum attr, uint32_t index) noexcept;
        void markAll(bgfx::Attrib::Enum attr) noexcept;
    };
} // namespace darmok