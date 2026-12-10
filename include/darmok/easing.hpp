#pragma once

#include <darmok/protobuf/easing.pb.h>
#include <math.h>
#include <glm/gtc/constants.hpp>
#include <cmath>
#include <unordered_map>
#include <string>
#include <optional>

namespace darmok
{
   using EasingDefinition = protobuf::Easing;
   using EasingType = EasingDefinition::Type;

   struct Easing final
    {
        using Definition = EasingDefinition;
        using Type = EasingType;

        template<typename T>
        static constexpr T stepped(float  /*position*/, T start, T  /*end*/)
        {
            return start;
        }

        template<typename T>
        static constexpr T linear(float position, T start, T end)
        {
            return static_cast<T>(((end - start) * position) + start);
        }

        template<typename T>
        static constexpr T quadraticIn(float position, T start, T end)
        {
            return static_cast<T>(((end - start) * position * position) + start);
        }

        template<typename T>
        static constexpr T quadraticOut(float position, T start, T end)
        {
            return static_cast<T>(((-(end - start)) * position * (position - 2)) + start);
        }

        template<typename T>
        static constexpr T quadraticInOut(float position, T start, T end)
        {
            position *= 2;
            if (position < 1)
            {
                return static_cast<T>((((end - start) / 2) * position * position) + start);
            }

            --position;
            return static_cast<T>(((-(end - start) / 2) * ((position * (position - 2)) - 1)) + start);
        }

        template<typename T>
        static constexpr T cubicIn(float position, T start, T end)
        {
            return static_cast<T>(((end - start) * position * position * position) + start);
        }

        template<typename T>
        static constexpr T cubicOut(float position, T start, T end)
        {
            --position;
            return static_cast<T>(((end - start) * ((position * position * position) + 1)) + start);
        }

        template<typename T>
        static constexpr T cubicInOut(float position, T start, T end)
        {
            position *= 2;
            if (position < 1)
            {
                return static_cast<T>((((end - start) / 2) * position * position * position) + start);
            }
            position -= 2;
            return static_cast<T>((((end - start) / 2) * ((position * position * position) + 2)) + start);
        }

        template<typename T>
        static constexpr T quarticIn(float position, T start, T end)
        {
            return static_cast<T>(((end - start) * position * position * position * position) + start);
        }

        template<typename T>
        static constexpr T quarticOut(float position, T start, T end)
        {
            --position;
            return static_cast<T>( (-(end - start) * ((position * position * position * position) - 1)) + start);
        }

        template<typename T>
        static constexpr T quarticInOut(float position, T start, T end)
        {
            position *= 2;
            if (position < 1)
            {
                return static_cast<T>((((end - start) / 2) * (position * position * position * position)) +
                                        start);
            }
            position -= 2;
            return static_cast<T>(((-(end - start) / 2) * ((position * position * position * position) - 2)) +
                                    start);
        }

        template<typename T>
        static constexpr T quinticIn(float position, T start, T end)
        {
            return static_cast<T>(((end - start) * position * position * position * position * position) + start);
        }

        template<typename T>
        static constexpr T quinticOut(float position, T start, T end)
        {
            position--;
            return static_cast<T>(((end - start) * ((position * position * position * position * position) + 1)) +
                                        start);
        }

        template<typename T>
        static constexpr T quinticInOut(float position, T start, T end)
        {
            position *= 2;
            if (position < 1)
            {
                return static_cast<T>(
                    (((end - start) / 2) * (position * position * position * position * position)) +
                    start);
            }
            position -= 2;
            return static_cast<T>(
                (((end - start) / 2) * ((position * position * position * position * position) + 2)) +
                start);
        }

        template<typename T>
        static constexpr T sinusoidalIn(float position, T start, T end)
        {
            return static_cast<T>((-(end - start) * std::cosf(position * glm::half_pi<float>())) + (end - start) + start);
        }

        template<typename T>
        static constexpr T sinusoidalOut(float position, T start, T end)
        {
            return static_cast<T>(((end - start) * std::sinf(position * glm::half_pi<float>())) + start);
        }

        template<typename T>
        static constexpr T sinusoidalInOut(float position, T start, T end)
        {
            return static_cast<T>(((-(end - start) / 2) * (std::cosf(position * glm::pi<float>()) - 1)) + start);
        }

        template<typename T>
        static constexpr T exponentialIn(float position, T start, T end)
        {
            return static_cast<T>(((end - start) * std::powf(2, 10 * (position - 1))) + start);
        }

        template<typename T>
        static constexpr T exponentialOut(float position, T start, T end)
        {
            return static_cast<T>(((end - start) * (-std::powf(2, -10 * position) + 1)) + start);
        }

        template<typename T>
        static constexpr T exponentialInOut(float position, T start, T end)
        {
            position *= 2;
            if (position < 1)
            {
                return static_cast<T>((((end - start) / 2) * std::powf(2, 10 * (position - 1))) + start);
            }
            --position;
            return static_cast<T>((((end - start) / 2) * (-std::powf(2, -10 * position) + 2)) + start);
        }

        template<typename T>
        static constexpr T circularIn(float position, T start, T end)
        {
            return static_cast<T>( (-(end - start) * (sqrtf(1 - (position * position)) - 1)) + start );
        }

        template<typename T>
        static constexpr T circularOut(float position, T start, T end)
        {
            --position;
            return static_cast<T>(((end - start) * (sqrtf(1 - (position * position)))) + start);
        }

        template<typename T>
        static constexpr T circularInOut(float position, T start, T end)
        {
            position *= 2;
            if (position < 1)
            {
                return static_cast<T>(((-(end - start) / 2) * (sqrtf(1 - (position * position)) - 1)) + start);
            }

            position -= 2;
            return static_cast<T>((((end - start) / 2) * (sqrtf(1 - (position * position)) + 1)) + start);
        }

        template<typename T>
        static constexpr T bounceIn(float position, T start, T end)
        {
            return (end - start) - bounceOut((1 - position), T(), (end - start)) + start;
        }

        template<typename T>
        static constexpr T bounceOut(float position, T start, T end)
        {
            T c = end - start;
            if(position < (1 / 2.75F))
            {
                return static_cast<T>((c * (7.5625F * position * position)) + start);
            }
            if(position < (2.0F / 2.75F))
            {
                float const postFix = position -= (1.5F / 2.75F);
                return static_cast<T>((c * ((7.5625F * (postFix)*position) + .75f)) + start);
            }
            else if(position < (2.5F / 2.75F))
            {
                float const postFix = position -= (2.25F / 2.75F);
                return static_cast<T>((c * ((7.5625F * (postFix)*position) + .9375f)) + start);
            }
            else
            {
                float const postFix = position -= (2.625F / 2.75F);
                return static_cast<T>((c * ((7.5625F * (postFix)*position) + .984375f)) + start);
            }
        }

        template<typename T>
        static constexpr T bounceInOut(float position, T start, T end)
        {
            if(position < 0.5F)
            {
                return static_cast<T>((bounceIn(position * 2, T(), (end - start)) * .5f) + start);
            }
            return static_cast<T>((bounceOut(((position * 2) - 1), T(), (end - start)) * .5f) + ((end - start) * .5f) + start);
        }

        template<typename T>
        static constexpr T elasticIn(float position, T start, T end)
        {
            if(position <= 0.00001F)
            {
                return start;
            }
            if(position >= 0.999F)
            {
                return end;
            }
            float const p = .3f;
            auto const a = end - start;
            float const s = p / 4;
            float const postFix = a * std::powf(2, 10 * (position -= 1));
            return static_cast<T>(-(postFix * std::sinf((position - s) * glm::two_pi<float>() / p)) + start);
        }

        template<typename T>
        static constexpr T elasticOut(float position, T start, T end)
        {
            if(position <= 0.00001F)
            {
                return start;
            }
            if(position >= 0.999F)
            {
                return end;
            }
            float const p = .3f;
            auto const a = end - start;
            float const s = p / 4;
            return static_cast<T>((a * std::powf(2, -10 * position) * std::sinf((position - s) * glm::two_pi<float>() / p)) + end);
        }

        template<typename T>
        static constexpr T elasticInOut(float position, T start, T end)
        {
            if(position <= 0.00001F)
            {
                return start;
            }
            if(position >= 0.999F)
            {
                return end;
            }
            position *= 2;
            float const p = (.3f * 1.5F);
            auto const a = end - start;
            float const s = p / 4;
            float postFix = NAN;

            if (position < 1)
            {
                postFix = a * std::powf(2, 10 * (position -= 1));
                return static_cast<T>((-0.5F * (postFix * std::sinf((position - s) * glm::two_pi<float>() / p))) + start);
            }
            postFix = a * std::powf(2, -10 * (position -= 1));
            return static_cast<T>((postFix * std::sinf((position - s) * glm::two_pi<float>() / p) * .5f) + end);
        }

        template<typename T>
        static constexpr T backIn(float position, T start, T end)
        {
            float const s = 1.70158F;
            float const postFix = position;
            return static_cast<T>(((end - start) * (postFix) * position * (((s + 1) * position) - s)) + start);
        }

        template<typename T>
        static constexpr T backOut(float position, T start, T end)
        {
            float const s = 1.70158F;
            position -= 1;
            return static_cast<T>(((end - start) * (((position) * position * (((s + 1) * position) + s)) + 1)) + start);
        }

        template<typename T>
        static constexpr T backInOut(float position, T start, T end)
        {
            float s = 1.70158F;
            float t = position;
            auto const b = start;
            auto const c = end - start;
            float const d = 1;
            s *= (1.525F);
            if ((t /= d / 2) < 1)
            {
                return static_cast<T>((c / 2 * (t * t * ((((s) + 1) * t) - s))) + b);
            }
            float const postFix = t -= 2;
            return static_cast<T>((c / 2 * (((postFix) * t * ((((s) + 1) * t) + s)) + 2)) + b);
        }


        static std::string_view getTypeName(Type type) noexcept;
        static std::optional<Type> readType(std::string_view name) noexcept;

        template<typename T>
        static constexpr T apply(Type type, float position, T start, T end)
        {
            switch (type)
            {
                case Definition::Linear:
                    return linear(position, start, end);
                case Definition::Stepped:
                    return stepped(position, start, end);
                case Definition::QuadraticIn:
                    return quadraticIn(position, start, end);
                case Definition::QuadraticOut:
                    return quadraticOut(position, start, end);
                case Definition::QuadraticInOut:
                    return quadraticInOut(position, start, end);
                case Definition::CubicIn:
                    return cubicIn(position, start, end);
                case Definition::CubicOut:
                    return cubicOut(position, start, end);
                case Definition::CubicInOut:
                    return cubicInOut(position, start, end);
                case Definition::QuarticIn:
                    return quarticIn(position, start, end);
                case Definition::QuarticOut:
                    return quarticOut(position, start, end);
                case Definition::QuarticInOut:
                    return quarticInOut(position, start, end);
                case Definition::QuinticIn:
                    return quinticIn(position, start, end);
                case Definition::QuinticOut:
                    return quinticOut(position, start, end);
                case Definition::QuinticInOut:
                    return quinticInOut(position, start, end);
                case Definition::SinusoidalIn:
                    return sinusoidalIn(position, start, end);
                case Definition::SinusoidalOut:
                    return sinusoidalOut(position, start, end);
                case Definition::SinusoidalInOut:
                    return sinusoidalInOut(position, start, end);
                case Definition::ExponentialIn:
                    return exponentialIn(position, start, end);
                case Definition::ExponentialOut:
                    return exponentialOut(position, start, end);
                case Definition::ExponentialInOut:
                    return exponentialInOut(position, start, end);
                case Definition::CircularIn:
                    return circularIn(position, start, end);
                case Definition::CircularOut:
                    return circularOut(position, start, end);
                case Definition::CircularInOut:
                    return circularInOut(position, start, end);
                case Definition::BounceIn:
                    return bounceIn(position, start, end);
                case Definition::BounceOut:
                    return bounceOut(position, start, end);
                case Definition::BounceInOut:
                    return bounceInOut(position, start, end);
                case Definition::ElasticIn:
                    return elasticIn(position, start, end);
                case Definition::ElasticOut:
                    return elasticOut(position, start, end);
                case Definition::ElasticInOut:
                    return elasticInOut(position, start, end);
                case Definition::BackIn:
                    return backIn(position, start, end);
                case Definition::BackOut:
                    return backOut(position, start, end);
                case Definition::BackInOut:
                    return backInOut(position, start, end);
                default:
                    return linear(position, start, end);
            }
        }
    };
}