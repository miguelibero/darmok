#include <algorithm>
#include <atomic>
#include <bx/allocator.h>
#include <bx/uint32_t.h>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <darmok/data.hpp>
#include <darmok/expected.hpp>
#include <darmok/image.hpp>
#include <darmok/math.hpp>
#include <darmok/multiarray.hpp>
#include <darmok/optional_ref.hpp>
#include <darmok/protobuf.hpp>
#include <darmok/stream.hpp>
#include <darmok/string.hpp>
#include <darmok/task.hpp>
#include <darmok/task_taskflow.hpp>
#include <darmok/texture.hpp>
#include <darmok/texture_pbr.hpp>
#include <filesystem>
#include <format>
#include <glm/common.hpp>
#include <glm/detail/type_vec2.hpp>
#include <glm/ext/scalar_constants.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>
#include <iterator>
#include <magic_enum/magic_enum_format.hpp>
#include <nlohmann/json_fwd.hpp>
#include <stop_token>
#include <thread>
#include <utility>
#include <vector>

namespace darmok
{
    namespace PbrTextureUtils
    {
        static uint32_t reverseBits(uint32_t bits)
        {
            bits = (bits << 16U) | (bits >> 16U);
            bits = ((bits & 0x55555555U) << 1U) |
                   ((bits & 0xAAAAAAAAU) >> 1U);
            bits = ((bits & 0x33333333U) << 2U) |
                   ((bits & 0xCCCCCCCCU) >> 2U);
            bits = ((bits & 0x0F0F0F0FU) << 4U) |
                   ((bits & 0xF0F0F0F0U) >> 4U);
            bits = ((bits & 0x00FF00FFU) << 8U) |
                   ((bits & 0xFF00FF00U) >> 8U);

            return bits;
        }

        static float radicalInverseVdC(uint32_t bits)
        {
            return static_cast<float>(reverseBits(bits)) *
                   2.3283064365386963e-10F;
        }

        static glm::vec2 hammersley(uint32_t i, uint32_t sampleCount)
        {
            return {
                static_cast<float>(i) /
                    static_cast<float>(sampleCount),

                radicalInverseVdC(i)};
        }

        static void buildBasis(
            glm::vec3 N,
            glm::vec3& T,
            glm::vec3& B)
        {
            const glm::vec3 up =
                std::abs(N.y) < 0.999F
                    ? glm::vec3(0, 1, 0)
                    : glm::vec3(1, 0, 0);

            T = glm::normalize(glm::cross(up, N));
            B = glm::cross(N, T);
        }

        static glm::vec3 importanceSampleGgx(
            glm::vec2 Xi,
            float alpha,
            glm::vec3 N = glm::vec3(0.0F, 0.0F, 1.0F))
        {
            const float alpha2 =
                alpha * alpha;

            const float phi =
                2.0F *
                glm::pi<float>() *
                Xi.x;

            const float cosTheta =
                std::sqrt(
                    (1.0F - Xi.y) /
                    (1.0F +
                     ((alpha2 - 1.0F) * Xi.y)));

            const float sinTheta =
                std::sqrt(
                    std::max(
                        0.0F,
                        1.0F -
                            (cosTheta * cosTheta)));

            glm::vec3 const H{
                std::cos(phi) * sinTheta,
                std::sin(phi) * sinTheta,
                cosTheta};

            glm::vec3 T;
            glm::vec3 B;

            buildBasis(N, T, B);

            return glm::normalize(
                T * H.x +
                B * H.y +
                N * H.z);
        }

        static float smithGgxCorrelated(
            float NoV,
            float NoL,
            float alpha)
        {
            const float alpha2 = alpha * alpha;

            const float lambdaV =
                NoL * std::sqrt(
                          (NoV * NoV * (1.0F - alpha2)) +
                          alpha2);

            const float lambdaL =
                NoV * std::sqrt(
                          (NoL * NoL * (1.0F - alpha2)) +
                          alpha2);

            return 0.5F /
                   std::max(
                       lambdaV + lambdaL,
                       1e-6F);
        }

        static float fresnelSchlick(
            float VoH,
            float F0)
        {
            const float f =
                std::pow(1.0F - VoH, 5.0F);

            return F0 + ((1.0F - F0) * f);
        }

        // returns {E(F0 = 1), E(F0 = 0)} in a single pass: the Fresnel term is linear in F0,
        // so F0 = 1 gives F = 1 and F0 = 0 gives F = (1 - VoH)^5
        static glm::vec2 integrateDirectionalAlbedo(
            float NoV,
            float alpha,
            uint32_t sampleCount)
        {
            const float sinThetaV =
                std::sqrt(
                    std::max(
                        0.0F,
                        1.0F - (NoV * NoV)));

            const glm::vec3 V{
                sinThetaV,
                0.0F,
                NoV};

            float resultF1 = 0.0F;
            float resultF0 = 0.0F;

            for(uint32_t i = 0; i < sampleCount; ++i)
            {
                const glm::vec2 xi =
                    hammersley(i, sampleCount);

                const glm::vec3 H =
                    importanceSampleGgx(
                        xi,
                        alpha);

                const float VoH =
                    std::max(
                        glm::dot(V, H),
                        0.0F);

                if(VoH <= 0.0F)
                {
                    continue;
                }

                const glm::vec3 L =
                    glm::normalize(
                        2.0F * VoH * H - V);

                const float NoL =
                    std::max(L.z, 0.0F);

                if(NoL <= 0.0F)
                {
                    continue;
                }

                const float NoH =
                    std::max(H.z, 0.0F);

                const float alpha2 =
                    alpha * alpha;

                const float denominator =
                    (NoH * NoH * (alpha2 - 1.0F)) +
                    1.0F;

                const float D =
                    alpha2 /
                    (glm::pi<float>() * denominator * denominator);

                const float Vterm =
                    smithGgxCorrelated(
                        NoV,
                        NoL,
                        alpha);

                const float pdf =
                    D * NoH /
                    std::max(
                        4.0F * VoH,
                        1e-6F);

                const float weight =
                    Vterm *
                    D *
                    NoL /
                    std::max(pdf, 1e-6F);

                resultF1 += weight;
                resultF0 += weight * fresnelSchlick(VoH, 0.0F);
            }

            return glm::vec2{resultF1, resultF0} /
                   static_cast<float>(sampleCount);
        }

        static float geometrySchlickGgx(
            float NoV,
            float alpha)
        {
            const float k =
                alpha / 2.0F;

            return NoV /
                   ((NoV * (1.0F - k)) + k);
        }

        static glm::vec3 cosineSampleHemisphere(
            glm::vec2 xi)
        {
            const float phi =
                2.0F * glm::pi<float>() * xi.x;

            const float cosTheta =
                std::sqrt(1.0F - xi.y);

            const float sinTheta =
                std::sqrt(xi.y);

            return {
                std::cos(phi) * sinTheta,
                std::sin(phi) * sinTheta,
                cosTheta};
        }

        static glm::vec2 directionToEquirectangularUv(glm::vec3 dir)
        {
            dir = glm::normalize(dir);

            const float u =
                (std::atan2(dir.z, dir.x) /
                 (2.0F * glm::pi<float>())) +
                0.5F;

            // v=0 is the top of the image (sky), v=1 is the bottom (ground);
            // matches Math::equirectangularUV convention
            const float v =
                0.5F -
                (std::asin(glm::clamp(dir.y, -1.0F, 1.0F)) /
                 glm::pi<float>());

            return {u, v};
        }

        static glm::vec3 sampleEquirectangular(
            const PixelArray2d& pixels,
            glm::vec3 direction)
        {
            glm::vec2 uv =
                directionToEquirectangularUv(direction);

            uv.x -= std::floor(uv.x);

            uv.y = glm::clamp(uv.y, 0.0F, 1.0F);

            // extent(0) = width, extent(1) = height; raw data is row-major from bimg
            const auto width = pixels.size().x;
            const auto height = pixels.size().y;

            const float x = uv.x * static_cast<float>(width - 1);
            const float y = uv.y * static_cast<float>(height - 1);

            const auto x0 = static_cast<uint32_t>(x);
            const auto y0 = static_cast<uint32_t>(y);

            const uint32_t x1 = (x0 + 1) % width;
            const uint32_t y1 = std::min(y0 + 1, height - 1);

            const float tx = x - static_cast<float>(x0);
            const float ty = y - static_cast<float>(y0);

            const auto* data = pixels.data();
            const auto fetch = [&](uint32_t px, uint32_t py) -> glm::vec3
            {
                return glm::vec3(data[(py * width) + px]);
            };

            const auto c00 = fetch(x0, y0);
            const auto c10 = fetch(x1, y0);
            const auto c01 = fetch(x0, y1);
            const auto c11 = fetch(x1, y1);

            return glm::mix(
                glm::mix(c00, c10, tx),
                glm::mix(c01, c11, tx),
                ty);
        }

        static glm::vec3 integrateIrradiance(
            const PixelArray2d& hdr,
            glm::vec3 N,
            uint32_t sampleCount)
        {
            glm::vec3 T;
            glm::vec3 B;

            buildBasis(N, T, B);

            glm::vec3 result{0.0F};

            for(uint32_t i = 0; i < sampleCount; ++i)
            {
                const glm::vec2 xi{
                    static_cast<float>(i) /
                        static_cast<float>(sampleCount),

                    radicalInverseVdC(i)};

                const glm::vec3 local =
                    cosineSampleHemisphere(xi);

                const glm::vec3 L =
                    glm::normalize(
                        T * local.x +
                        B * local.y +
                        N * local.z);

                const float NoL =
                    std::max(glm::dot(N, L), 0.0F);

                result +=
                    sampleEquirectangular(
                        hdr,
                        L) *
                    NoL;
            }

            return result *
                   (glm::pi<float>() /
                    static_cast<float>(sampleCount));
        }

        static float geometrySmith(
            float NoV,
            float NoL,
            float alpha)
        {
            return geometrySchlickGgx(NoV, alpha) *
                   geometrySchlickGgx(NoL, alpha);
        }

        static glm::vec2 integrateBrdf(
            float NoV,
            float alpha,
            uint32_t sampleCount)
        {
            const float sinThetaV =
                std::sqrt(
                    std::max(
                        0.0F,
                        1.0F - (NoV * NoV)));

            const glm::vec3 V{
                sinThetaV,
                0.0F,
                NoV};

            float A = 0.0F;
            float B = 0.0F;

            for(uint32_t i = 0; i < sampleCount; ++i)
            {
                const glm::vec2 Xi =
                    hammersley(i, sampleCount);

                const glm::vec3 H =
                    importanceSampleGgx(
                        Xi,
                        alpha);

                const float VoH =
                    std::max(
                        glm::dot(V, H),
                        0.0F);

                const glm::vec3 L =
                    glm::normalize(
                        2.0F * VoH * H - V);

                const float NoL =
                    std::max(L.z, 0.0F);

                if(NoL <= 0.0F)
                {
                    continue;
                }

                const float NoH =
                    std::max(H.z, 0.0F);

                const float G =
                    geometrySmith(
                        NoV,
                        NoL,
                        alpha);

                const float GVis =
                    (G * VoH) /
                    std::max(
                        NoH * NoV,
                        1e-6F);

                const float Fc =
                    std::pow(
                        1.0F - VoH,
                        5.0F);

                A += (1.0F - Fc) * GVis;
                B += Fc * GVis;
            }

            const float invSampleCount =
                1.0F / static_cast<float>(sampleCount);

            return {
                A * invSampleCount,
                B * invSampleCount};
        }

        static glm::vec3 integratePrefilteredEnvironment(
            const PixelArray2d& hdr,
            glm::vec3 R,
            float alpha,
            uint32_t sampleCount)
        {
            glm::vec3 result{0.0F};
            float totalWeight = 0.0F;

            for(uint32_t i = 0; i < sampleCount; ++i)
            {
                const glm::vec2 Xi{
                    static_cast<float>(i) /
                        static_cast<float>(sampleCount),

                    radicalInverseVdC(i)};

                const glm::vec3 H =
                    importanceSampleGgx(
                        Xi,
                        alpha, R);

                const glm::vec3 L =
                    glm::normalize(
                        2.0F *
                            glm::dot(R, H) *
                            H -
                        R);

                const float NoL =
                    std::max(
                        glm::dot(R, L),
                        0.0F);

                if(NoL <= 0.0F)
                {
                    continue;
                }

                result +=
                    sampleEquirectangular(
                        hdr,
                        L) *
                    NoL;

                totalWeight += NoL;
            }

            return totalWeight > 0.0F
                       ? result / totalWeight
                       : glm::vec3(0.0F);
        }

        // RG16F = 2 half-floats per pixel. Use uint32_t for the length type so
        // totalSize doesn't overflow (256*256=65536 > uint16_t max).
        using HalfFloatPixelArray2d = Array2d<glm::vec<2, uint16_t>, uint32_t>;

        static Definition createHalfFloatDefinition(const HalfFloatPixelArray2d& pixels, uint16_t size)
        {
            Definition def;
            auto& config = *def.mutable_config();

            def.set_data(pixels.dataView().stringView());
            config.mutable_size()->set_x(size);
            config.mutable_size()->set_y(size);
            config.set_format(Texture::Definition::RG16F);
            config.set_type(Texture::Definition::Texture2D);
            config.set_mips(false);
            config.set_depth(1);
            config.set_layers(1);

            return def;
        }

        // runs fn(row) for every row, concurrently: the rows are taken by one task per core,
        // each running on the queue (without a queue they just run one after the other)
        template <typename F>
        static Task<void> forEachRow(std::stop_token stop, OptionalRef<ICallQueue> queue, uint16_t rows, F& fn)
        {
            auto const taskCount = std::clamp<size_t>(std::thread::hardware_concurrency(), 1, rows);
            std::atomic<uint16_t> next{0};
            auto worker = [&](std::stop_token /*stop*/) -> Task<void>
            {
                co_await runOnQueue(queue, [&]
                                    {
                    for(auto y = next.fetch_add(1); y < rows; y = next.fetch_add(1))
                    {
                        fn(y);
                    } });
            };
            std::vector<Task<void>> tasks;
            tasks.reserve(taskCount);
            for(size_t i = 0; i < taskCount; ++i)
            {
                tasks.push_back(worker(stop));
            }
            co_await whenAll(stop, std::move(tasks));
        }

        Task<Definition> createAlbedoLutDefinition(std::stop_token stop, OptionalRef<ICallQueue> queue, uint16_t size, uint32_t sampleCount)
        {
            HalfFloatPixelArray2d pixels{size};

            auto fillRow = [&](uint16_t y)
            {
                const float alpha =
                    std::max(
                        static_cast<float>(y) /
                            static_cast<float>(size - 1),
                        0.001F);

                for(uint16_t x = 0; x < size; ++x)
                {
                    // X = NdotV
                    const float NoV =
                        std::max(
                            static_cast<float>(x) /
                                static_cast<float>(size - 1),
                            0.001F);

                    // x = F0 = 1, y = F0 = 0
                    const glm::vec2 result =
                        integrateDirectionalAlbedo(NoV, alpha, sampleCount);

                    pixels(x, y) = {
                        bx::halfFromFloat(result.x),
                        bx::halfFromFloat(result.y)};
                }
            };
            co_await forEachRow(stop, queue, size, fillRow);

            co_return createHalfFloatDefinition(std::move(pixels), size);
        }

        Task<Definition> createBrdfLutDefinition(std::stop_token stop, OptionalRef<ICallQueue> queue, uint16_t size, uint32_t sampleCount)
        {
            HalfFloatPixelArray2d pixels{size};

            auto fillRow = [&](uint16_t y)
            {
                // Y = perceptual roughness.
                const float roughness =
                    static_cast<float>(y) /
                    static_cast<float>(size - 1);

                const float alpha = roughness * roughness;

                for(uint16_t x = 0; x < size; ++x)
                {
                    // X = NdotV.
                    //
                    // Avoid exactly zero because several terms
                    // contain 1 / NdotV.
                    const float NoV =
                        std::max(
                            static_cast<float>(x) /
                                static_cast<float>(size - 1),
                            0.001F);

                    const glm::vec2 result =
                        integrateBrdf(
                            NoV,
                            alpha,
                            sampleCount);

                    pixels(x, y) = {
                        bx::halfFromFloat(result.x),
                        bx::halfFromFloat(result.y)};
                }
            };
            co_await forEachRow(stop, queue, size, fillRow);

            co_return createHalfFloatDefinition(std::move(pixels), size);
        }

        static Definition createEnvironmentIrradianceDefinition(const PixelArray2d& source, uint32_t size, uint32_t sampleCount)
        {
            // 6 faces × width × height × RGBA
            PixelArray3d result{6, size, size};

            for(uint32_t face = 0; face < 6; ++face)
            {
                for(uint32_t y = 0; y < size; ++y)
                {
                    for(uint32_t x = 0; x < size; ++x)
                    {
                        glm::vec3 const N =
                            Math::cubeDirection(face, x, y, size);

                        glm::vec3 const irradiance =
                            integrateIrradiance(
                                source,
                                N,
                                sampleCount);

                        result[face][y][x] = glm::vec4{irradiance, 1.0F};
                    }
                }
            }

            Definition def;
            auto& config = *def.mutable_config();

            def.set_data(result.dataView().stringView());
            config.mutable_size()->set_x(size);
            config.mutable_size()->set_y(size);
            config.set_format(Texture::Definition::RGBA32F);
            config.set_type(Texture::Definition::CubeMap);
            config.set_mips(false);
            config.set_depth(1);
            config.set_layers(1);

            return def;
        }

        static Definition createEnvironmentPrefilteredDefinition(const PixelArray2d& source, uint16_t size, uint32_t sampleCount)
        {
            // mipCount x 6 faces × width × height × RGBA
            auto const mipCount = Image::getMipCountForSize(size);
            std::vector<PixelArray2d::value_type> result;

            for(uint32_t mipNum = 0; mipNum < mipCount; ++mipNum)
            {
                uint32_t mipSize = size >> mipNum;
                mipSize = std::max(uint32_t{1}, mipSize);
                PixelArray3d mip{6, mipSize, mipSize};

                float const roughness =
                    mipCount > 1
                        ? static_cast<float>(mipNum) / static_cast<float>(mipCount - 1)
                        : 0.0F;

                auto const alpha = roughness * roughness;

                for(uint32_t face = 0; face < 6; ++face)
                {
                    for(uint32_t y = 0; y < mipSize; ++y)
                    {
                        for(uint32_t x = 0; x < mipSize; ++x)
                        {
                            glm::vec3 const N =
                                Math::cubeDirection(
                                    face,
                                    x,
                                    y,
                                    mipSize);

                            glm::vec3 prefilteredColor(0.0F);
                            float totalWeight = 0.0F;

                            for(uint32_t i = 0;
                                i < sampleCount;
                                ++i)
                            {
                                glm::vec2 Xi;

                                Xi.x =
                                    static_cast<float>(i) /
                                    static_cast<float>(sampleCount);

                                Xi.y =
                                    radicalInverseVdC(i);

                                glm::vec3 const H =
                                    importanceSampleGgx(
                                        Xi,
                                        alpha,
                                        N);

                                glm::vec3 const L =
                                    glm::normalize(
                                        glm::reflect(-N, H));

                                float const NoL =
                                    glm::max(
                                        glm::dot(N, L),
                                        0.0F);

                                if(NoL > 0.0F)
                                {
                                    glm::vec3 const radiance =
                                        sampleEquirectangular(
                                            source,
                                            L);

                                    prefilteredColor +=
                                        radiance * NoL;

                                    totalWeight += NoL;
                                }
                            }

                            if(totalWeight > 0.0F)
                            {
                                prefilteredColor /= totalWeight;
                            }

                            mip[face][y][x] = glm::vec4(prefilteredColor, 1.0F);
                        }
                    }
                }
                result.insert(result.end(),
                              std::make_move_iterator(mip.begin()),
                              std::make_move_iterator(mip.end()));
            }

            Definition def;
            auto& config = *def.mutable_config();

            DataView const dataView{result.data(), result.size() * sizeof(PixelArray2d::value_type)};

            def.set_data(dataView.stringView());
            config.mutable_size()->set_x(size);
            config.mutable_size()->set_y(size);
            config.set_format(Texture::Definition::RGBA32F);
            config.set_type(Texture::Definition::CubeMap);
            config.set_mips(true);
            config.set_depth(1);
            config.set_layers(1);

            return def;
        }
    } // namespace PbrTextureUtils

    void GeneratedTextureConfig::parse(const nlohmann::json& json) noexcept
    {
        StreamUtils::tryLog([&]
                            {
        auto itr = json.find("outputPath");
        if(itr != json.end())
        {
            outputPath = *itr;
        }
        itr = json.find("size");
        if(itr != json.end())
        {
            size = *itr;
        }
        itr = json.find("samples");
        if(itr != json.end())
        {
            samples = *itr;
        } });
    }

    Task<expected<GeneratedTexturesFileImporter::Effect, std::string>> GeneratedTexturesFileImporter::prepare(std::stop_token /*stop*/, const Input& input) noexcept
    {
        const auto& json = input.config;
        Effect effect;
        // the importer is reused for every file
        _textures.clear();
        if(!std::filesystem::is_directory(input.path))
        {
            co_return effect;
        }
        if(json.is_null())
        {
            co_return effect;
        }
        auto itr = json.find("albedoLut");
        if(itr != json.end())
        {
            auto& file = _textures[TextureType::AlbedoLut];
            file = TextureConfig{.outputPath = "albedo_lut.bin", .size = 512, .samples = 2048};
            file.parse(*itr);
            effect.outputs.emplace_back(file.outputPath, true);
        }
        itr = json.find("brdfLut");
        if(itr != json.end())
        {
            auto& file = _textures[TextureType::BrdfLut];
            file = TextureConfig{.outputPath = "brdf_lut.bin", .size = 256, .samples = 1024};
            file.parse(*itr);
            effect.outputs.emplace_back(file.outputPath, true);
        }
        itr = json.find("outputFormat");
        _outputFormat = OutputFormat::Binary;
        if(itr != json.end())
        {
            std::string const val{*itr};
            auto format = protobuf::getFormat(val);
            if(!format)
            {
                co_return unexpected{"unknown output format " + val};
            }
            _outputFormat = format.value();
        }
        else if(!_textures.empty())
        {
            _outputFormat = protobuf::getPathFormat(_textures.begin()->second.outputPath);
        }
        co_return effect;
    }

    Task<expected<void, std::string>> GeneratedTexturesFileImporter::run(std::stop_token stop, const Input& input, Config& config) noexcept
    {
        // the rows of the textures are computed concurrently on the workers of this executor
        tf::Executor executor;
        ExecutorCallQueue queue{executor};
        size_t i = 0;
        for(auto& [texType, texConfig] : _textures)
        {
            if(config.outputStreams.size() <= i || !config.outputStreams[i])
            {
                ++i;
                continue;
            }
            auto& out = *config.outputStreams[i++];
            Texture::Definition def;
            switch(texType)
            {
            case TextureType::AlbedoLut:
            {
                def = co_await PbrTextureUtils::createAlbedoLutDefinition(stop, queue, texConfig.size, texConfig.samples);
                break;
            }
            case TextureType::BrdfLut:
            {
                def = co_await PbrTextureUtils::createBrdfLutDefinition(stop, queue, texConfig.size, texConfig.samples);
                break;
            }
            }
            auto result = protobuf::write(def, out, _outputFormat);
            if(!result)
            {
                co_return result;
            }
        }
        co_return expected<void, std::string>{};
    }

    const std::string& GeneratedTexturesFileImporter::getName() const noexcept
    {
        static const std::string name = "generated_textures";
        return name;
    }

    EnvironmentTextureFileImporter::EnvironmentTextureFileImporter(OptionalRef<bx::AllocatorI> alloc) noexcept
        : _alloc{std::move(alloc)}
    {
    }

    Task<expected<EnvironmentTextureFileImporter::Effect, std::string>> EnvironmentTextureFileImporter::prepare(std::stop_token /*stop*/, const Input& input) noexcept
    {
        Effect effect;
        // the importer is reused for every file
        _textures.clear();
        const auto& json = input.config;
        if(json.is_null())
        {
            co_return effect;
        }

        auto const addOutput = [&](const std::filesystem::path& path)
        {
            auto str = path.string();
            StringUtils::replace(str, "{name}", input.path.stem().string());
            effect.outputs.emplace_back(str, true);
        };

        auto itr = json.find("irradiance");
        if(itr != json.end())
        {
            auto& file = _textures[TextureType::Irradiance];
            file = TextureConfig{.outputPath = "{name}_env_irradiance.bin", .size = 32, .samples = 256};
            file.parse(*itr);
            addOutput(file.outputPath);
        }
        itr = json.find("prefiltered");
        if(itr != json.end())
        {
            auto& file = _textures[TextureType::Prefiltered];
            file = TextureConfig{.outputPath = "{name}_env_prefiltered.bin", .size = 128, .samples = 1024};
            file.parse(*itr);
            addOutput(file.outputPath);
        }
        _outputFormat = OutputFormat::Binary;
        itr = json.find("outputFormat");
        if(itr != json.end())
        {
            std::string const val{*itr};
            auto format = protobuf::getFormat(val);
            if(!format)
            {
                co_return unexpected{"unknown output format " + val};
            }
            _outputFormat = format.value();
        }
        else if(!_textures.empty())
        {
            _outputFormat = protobuf::getPathFormat(_textures.begin()->second.outputPath);
        }
        co_return effect;
    }

    Task<expected<void, std::string>> EnvironmentTextureFileImporter::run(std::stop_token /*stop*/, const Input& input, Config& config) noexcept
    {
        using namespace PbrTextureUtils;

        auto& alloc = _alloc ? *_alloc : _defaultAlloc;
        auto dataResult = Data::fromFile(input.path, alloc);
        if(!dataResult)
        {
            co_return unexpected{StringUtils::format("Failed to read file: {}", dataResult.error())};
        }
        auto imgResult = Image::load(dataResult.value(), alloc);
        if(!imgResult)
        {
            co_return unexpected{StringUtils::format("Failed to load image: {}", imgResult.error())};
        }
        auto arrayResult = imgResult->getPixels();
        if(!arrayResult)
        {
            co_return unexpected{StringUtils::format("Failed to convert image mip to array: {}", arrayResult.error())};
        }

        auto const pixels = std::move(arrayResult).value();

        size_t i = 0;
        for(auto& [texType, texConfig] : _textures)
        {
            if(config.outputStreams.size() <= i || !config.outputStreams[i])
            {
                ++i;
                continue;
            }
            auto& out = *config.outputStreams[i++];
            Texture::Definition def;
            switch(texType)
            {
            case TextureType::Irradiance:
            {
                def = createEnvironmentIrradianceDefinition(pixels, texConfig.size, texConfig.samples);
                break;
            }
            case TextureType::Prefiltered:
            {
                def = createEnvironmentPrefilteredDefinition(pixels, texConfig.size, texConfig.samples);
                break;
            }
            }
            auto result = protobuf::write(def, out, _outputFormat);
            if(!result)
            {
                co_return result;
            }
        }
        co_return expected<void, std::string>{};
    }

    const std::string& EnvironmentTextureFileImporter::getName() const noexcept
    {
        static const std::string name = "env_texture";
        return name;
    }
} // namespace darmok
