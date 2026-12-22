#pragma once

#include <darmok/data.hpp>
#include <darmok/expected.hpp>
#include <darmok/export.h>
#include <darmok/optional_ref.hpp>
#include <darmok/string.hpp>
#include <darmok/task.hpp>

#include <algorithm>
#include <coroutine>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace darmok
{
    template <typename Type, typename Arg>
    class DARMOK_EXPORT BX_NO_VTABLE IBasicLoader
    {
      public:
        using Resource = Type;
        using Error = std::string;
        using Result = expected<std::shared_ptr<Resource>, Error>;
        using Argument = Arg;
        virtual ~IBasicLoader() = default;

        [[nodiscard]] Result load(Argument arg) noexcept
        {
            auto outcome = blockOn(loadAsync(std::stop_token{}, std::move(arg)));
            if(!outcome)
            {
                return unexpected<Error>{"task stopped"};
            }
            return std::move(*outcome);
        }

        [[nodiscard]] virtual Task<Result> loadAsync(std::stop_token, Argument arg) noexcept = 0;

        [[nodiscard]] virtual Task<Result> forceLoadAsync(std::stop_token stop, Argument arg) noexcept
        {
            return loadAsync(std::move(stop), std::move(arg));
        }
    };

    template <typename Type>
    using ILoader = IBasicLoader<Type, std::filesystem::path>;

    template <typename Interface>
    class DARMOK_EXPORT ThreadSafeLoader : public Interface
    {
      public:
        void setWorkCallQueue(OptionalRef<ICallQueue> queue) noexcept
        {
            _queue = queue;
        }

      protected:
        OptionalRef<ICallQueue> _queue;
    };

    template <typename Interface>
    class DARMOK_EXPORT DataDecodingLoader : public ThreadSafeLoader<Interface>
    {
      public:
        using Result = Interface::Result;
        using Argument = Interface::Argument;

        Task<Result> loadAsync(std::stop_token stop, Argument path) noexcept override
        {
            auto dataResult = co_await _dataLoader.loadAsync(stop, path);
            if(!dataResult)
            {
                co_return unexpected<std::string>{std::move(dataResult).error()};
            }
            auto data = std::move(dataResult).value();
            co_return co_await runOnQueue(this->_queue, [this, &path, &data]
            {
                return decode(path, std::move(data));
            });
        }

      protected:
        DataDecodingLoader(IDataLoader& dataLoader) noexcept
            : _dataLoader{dataLoader}
        {
        }

        [[nodiscard]] virtual Result decode(const std::filesystem::path& path, Data&& data) noexcept = 0;

        IDataLoader& _dataLoader;
    };

    template <typename Interface>
    class DARMOK_EXPORT EmptyLoader final : public Interface
    {
      public:
        using Resource = Interface::Resource;
        using Result = Interface::Result;
        using Error = Interface::Error;

        Task<Result> loadAsync(std::stop_token /*unused*/, std::filesystem::path path) noexcept override
        {
            co_return unexpected<Error>{"empty"};
        }
    };

    template <typename Interface>
    class DARMOK_EXPORT MultiLoader : public Interface
    {
      public:
        using Resource = Interface::Resource;
        using Result = Interface::Result;
        using Error = Interface::Error;

        struct Element final
        {
            std::reference_wrapper<Interface> loader;
            std::vector<std::string> exts;
        };
        using Elements = std::vector<Element>;

      protected:
        Elements _loaders;

        [[nodiscard]] std::vector<std::string> splitExtensions(const std::string& exts) const noexcept
        {
            auto vec = StringUtils::split(";", exts);
            std::erase_if(vec, [](const std::string& ext)
            {
                return ext.empty();
            });
            return vec;
        }

        void addLoaders() noexcept
        {
        }

        template <typename T, typename... Rest>
        void addLoaders(T& first, Rest&... rest) noexcept
        {
            _loaders.emplace_back(first);
            addLoaders(rest...);
        }

        std::vector<std::reference_wrapper<Interface>> getLoaders(const std::filesystem::path& path) noexcept
        {
            std::vector<std::reference_wrapper<Interface>> loaders;
            auto const ext = path.extension();
            for(auto& [loader, exts] : _loaders)
            {
                if(exts.empty())
                {
                    continue;
                }
                auto const itr = std::ranges::find(exts, ext.string());
                if(itr == exts.end())
                {
                    continue;
                }
                loaders.push_back(loader);
            }
            for(auto& [loader, exts] : _loaders)
            {
                if(exts.empty())
                {
                    loaders.push_back(loader);
                }
            }
            return loaders;
        }

      public:
        template <typename... Args>
        MultiLoader(Args&... loaders) noexcept
        {
            _loaders.reserve(sizeof...(loaders));
            addLoaders(loaders...);
        }

        void addFront(Interface& loader, const std::string& exts = "") noexcept
        {
            _loaders.emplace(_loaders.begin(), loader, splitExtensions(exts));
        }

        void addBack(Interface& loader, const std::string& exts = "") noexcept
        {
            _loaders.emplace_back(loader, splitExtensions(exts));
        }

        Task<Result> loadAsync(std::stop_token stop, std::filesystem::path path) noexcept override
        {
            co_return co_await loadAsyncImpl(stop, std::move(path), false);
        }

        Task<Result> forceLoadAsync(std::stop_token stop, std::filesystem::path path) noexcept override
        {
            co_return co_await loadAsyncImpl(stop, std::move(path), true);
        }

      private:
        Task<Result> loadAsyncImpl(std::stop_token stop, std::filesystem::path path, bool force) noexcept
        {
            std::vector<std::string> errors;
            for(auto const loader : getLoaders(path))
            {
                auto result = force ? co_await loader.get().forceLoadAsync(stop, path)
                                    : co_await loader.get().loadAsync(stop, path);
                if(result)
                {
                    co_return result;
                }
                errors.push_back(std::move(result).error());
            }
            if(errors.empty())
            {
                co_return unexpected<Error>{"no loader for " + path.string()};
            }
            co_return unexpected{StringUtils::joinErrors(errors)};
        }
    };

    template <typename Arg = std::filesystem::path>
    class DARMOK_EXPORT BX_NO_VTABLE IBasicLoaderCache
    {
      public:
        using Argument = Arg;
        virtual ~IBasicLoaderCache() = default;

        [[nodiscard]] virtual bool isCached(Argument arg) const noexcept = 0;
        virtual bool releaseCache(Argument arg) noexcept = 0;
        virtual expected<bool, std::string> reloadCache(Argument arg) noexcept = 0;
        virtual void clearCache() noexcept = 0;
        virtual void pruneCache() noexcept = 0;
    };

    using ILoaderCache = IBasicLoaderCache<>;

    template <typename Interface>
    class DARMOK_EXPORT BX_NO_VTABLE ICachedLoader : public Interface, public IBasicLoaderCache<typename Interface::Argument>
    {
      public:
        using Argument = Interface::Argument;
        using Result = Interface::Result;
        using Resource = Interface::Resource;

        virtual Result forceLoad(Argument arg) noexcept = 0;
        virtual bool releaseResourceCache(const Resource& res) noexcept = 0;
        [[nodiscard]] virtual bool isResourceCached(const Resource& res) const noexcept = 0;

        expected<bool, std::string> reloadCache(Argument arg) noexcept override
        {
            auto result = forceLoad(std::move(arg));
            if(!result)
            {
                return unexpected{std::move(result).error()};
            }
            return result.value() != nullptr;
        }
    };

    template <typename Interface>
    class DARMOK_EXPORT CachedLoader : public ICachedLoader<Interface>
    {
      public:
        using Resource = Interface::Resource;
        using Argument = Interface::Argument;
        using Result = Interface::Result;

        Result forceLoad(Argument arg) noexcept override
        {
            auto result = doLoad(arg);
            if(result)
            {
                std::scoped_lock const lock{_mutex};
                _cache[arg] = result.value();
            }
            return result;
        }

        Task<Result> loadAsync(std::stop_token /*unused*/, Argument arg) noexcept override
        {
            co_await stopPoint();
            if(auto res = getCached(arg))
            {
                co_return res;
            }
            co_return forceLoad(arg);
        }

        Task<Result> forceLoadAsync(std::stop_token /*unused*/, Argument arg) noexcept override
        {
            co_await stopPoint();
            co_return forceLoad(arg);
        }

        bool releaseCache(Argument arg) noexcept override
        {
            std::scoped_lock const lock{_mutex};
            auto itr = _cache.find(arg);
            if(itr == _cache.end())
            {
                return false;
            }
            _cache.erase(itr);
            return true;
        }

        bool releaseResourceCache(const Resource& res) noexcept override
        {
            std::scoped_lock const lock{_mutex};
            auto itr = std::ranges::find_if(_cache, [&res](auto& elm)
            {
                return elm.second.lock().get() == &res;
            });
            if(itr == _cache.end())
            {
                return false;
            }
            _cache.erase(itr);
            return true;
        }

        void clearCache() noexcept override
        {
            std::scoped_lock const lock{_mutex};
            _cache.clear();
        }

        void pruneCache() noexcept override
        {
            std::scoped_lock const lock{_mutex};
            for(auto itr = _cache.begin(); itr != _cache.end();)
            {
                if(itr->second.expired())
                {
                    itr = _cache.erase(itr);
                }
                else
                {
                    ++itr;
                }
            }
        }

        bool isCached(Argument arg) const noexcept override
        {
            std::scoped_lock const lock{_mutex};
            return _cache.contains(arg);
        }

        bool isResourceCached(const Resource& res) const noexcept override
        {
            std::scoped_lock const lock{_mutex};
            return std::ranges::any_of(_cache, [&res](auto& elm)
            {
                return elm.second.lock().get() == &res;
            });
        }

      protected:
        virtual Result doLoad(Argument arg) noexcept = 0;

      private:
        std::shared_ptr<Resource> getCached(const Argument& arg) const noexcept
        {
            std::scoped_lock const lock{_mutex};
            auto const itr = _cache.find(arg);
            return itr == _cache.end() ? nullptr : itr->second.lock();
        }

        mutable std::mutex _mutex;
        std::unordered_map<Argument, std::weak_ptr<Resource>> _cache;
    };

    template <typename Interface>
    class DARMOK_EXPORT MultiCachedLoader : public MultiLoader<Interface>
    {
      public:
        using Base = MultiLoader<Interface>;
        using Result = Interface::Result;
        using Error = Interface::Error;
        using Resource = Interface::Resource;

        template <typename... Args>
        MultiCachedLoader(Args&... loaders) noexcept
            : Base(loaders...)
        {
        }

        Result forceLoad(std::filesystem::path path) noexcept override
        {
            std::vector<std::string> errors;
            for(auto const loader : Base::getLoaders(path))
            {
                auto result = loader.get().forceLoad(path);
                if(result)
                {
                    return result;
                }
                errors.push_back(result.error());
            }
            return unexpected<Error>{StringUtils::joinErrors(errors)};
        }

        expected<bool, std::string> reloadCache(std::filesystem::path path) noexcept override
        {
            auto loaders = Base::getLoaders(path);
            for(auto const loader : loaders)
            {
                if(loader.get().isCached(path))
                {
                    return loader.get().reloadCache(path);
                }
            }
            std::vector<std::string> errors;
            for(auto const loader : loaders)
            {
                auto result = loader.get().reloadCache(path);
                if(result)
                {
                    return result;
                }
                errors.push_back(std::move(result).error());
            }
            if(errors.empty())
            {
                return unexpected<std::string>{"no loader for " + path.string()};
            }
            return unexpected<std::string>{StringUtils::joinErrors(errors)};
        }

        bool releaseCache(std::filesystem::path path) noexcept override
        {
            auto changed = false;
            for(auto& [loader, exts] : Base::_loaders)
            {
                if(loader.get().releaseCache(path))
                {
                    changed = true;
                }
            }
            return changed;
        }

        bool releaseResourceCache(const Resource& res) noexcept override
        {
            for(auto& [loader, exts] : Base::_loaders)
            {
                if(loader.get().releaseResourceCache(res))
                {
                    return true;
                }
            }
            return false;
        }

        void clearCache() noexcept override
        {
            for(auto& [loader, exts] : Base::_loaders)
            {
                loader.get().clearCache();
            }
        }

        void pruneCache() noexcept override
        {
            for(auto& [loader, exts] : Base::_loaders)
            {
                loader.get().pruneCache();
            }
        }

        [[nodiscard]] bool isCached(std::filesystem::path path) const noexcept override
        {
            auto cached = false;
            for(auto& [loader, exts] : Base::_loaders)
            {
                if(loader.get().isCached(path))
                {
                    cached = true;
                }
            }
            return cached;
        }

        [[nodiscard]] bool isResourceCached(const Resource& res) const noexcept override
        {
            auto cached = false;
            for(auto& [loader, exts] : Base::_loaders)
            {
                if(loader.get().isResourceCached(res))
                {
                    cached = true;
                }
            }
            return cached;
        }
    };

    template <typename Interface, typename DefinitionType>
    class DARMOK_EXPORT BX_NO_VTABLE IFromDefinitionLoader : public ICachedLoader<Interface>
    {
      public:
        using Resource = ICachedLoader<Interface>::Resource;
        using Argument = ICachedLoader<Interface>::Argument;
        using Result = ICachedLoader<Interface>::Result;
        using Error = ICachedLoader<Interface>::Error;
        using Definition = DefinitionType;
        using DefinitionResult = expected<std::shared_ptr<Definition>, std::string>;

        [[nodiscard]] virtual std::shared_ptr<Definition> getDefinition(const Resource& res) const noexcept = 0;
        [[nodiscard]] virtual std::shared_ptr<Resource> getResource(const Definition& def) const noexcept = 0;
        virtual Result loadResource(std::shared_ptr<Definition> def, bool force = false) noexcept = 0;
        virtual Result reloadResource(const Definition& def) noexcept = 0;
        virtual DefinitionResult reloadDefinition(const Definition& def) noexcept = 0;
        virtual DefinitionResult loadDefinition(Argument arg, bool force = false) noexcept = 0;
        virtual bool releaseDefinitionCache(const Definition& def) noexcept = 0;
        [[nodiscard]] virtual bool isDefinitionCached(const Definition& def) const noexcept = 0;
    };

    template <typename T, typename Def = T::Definition>
    concept HasStaticDefinitionLoad = requires(const Def& def) {
        { T::load(def) } -> std::same_as<expected<T, std::string>>;
    };

    template <typename T, typename Def = T::Definition>
    concept HasDefinitionLoad = requires(T& c, const Def& def) {
        { c.load(def) } -> std::same_as<expected<void, std::string>>;
    };

    template <typename Interface, typename DefinitionLoader>
    class DARMOK_EXPORT FromDefinitionLoader : public Interface
    {
      public:
        using Result = Interface::Result;
        using Argument = Interface::Argument;
        using Resource = Interface::Resource;
        using Error = Interface::Error;
        using Definition = DefinitionLoader::Resource;
        using DefinitionResult = DefinitionLoader::Result;

        FromDefinitionLoader(DefinitionLoader& defLoader) noexcept
            : _defLoader{defLoader}
        {
        }

        using Interface::load;

        Task<Result> loadAsync(std::stop_token stop, Argument arg) noexcept override
        {
            while(true)
            {
                if(auto const def = getCachedDefinition(arg))
                {
                    co_return loadResource(def);
                }
                if(!_pending.isPending(arg))
                {
                    break;
                }
                co_await _pending.wait(arg);
            }
            auto const pending = _pending.start(arg);

            auto defResult = co_await fetchDefinition(stop, arg, false);
            if(!defResult)
            {
                co_return unexpected<Error>{std::move(defResult).error()};
            }
            co_return loadResource(defResult.value());
        }

        Task<Result> forceLoadAsync(std::stop_token stop, Argument arg) noexcept override
        {
            auto defResult = co_await fetchDefinition(stop, arg, true);
            if(!defResult)
            {
                co_return unexpected<Error>{std::move(defResult).error()};
            }
            co_return loadResource(defResult.value(), true);
        }

        Result forceLoad(Argument arg) noexcept override
        {
            auto defResult = loadDefinition(arg, true);
            if(!defResult)
            {
                return unexpected<Error>{defResult.error()};
            }
            return loadResource(*defResult, true);
        }

        expected<bool, std::string> reloadCache(Argument arg) noexcept override
        {
            auto const def = getCachedDefinition(arg);
            if(def && getResource(*def))
            {
                auto result = reloadResource(*def);
                if(result && result.value())
                {
                    return true;
                }
                if(!result && getCachedDefinition(arg) == def)
                {
                    return unexpected<std::string>{std::move(result).error()};
                }
            }
            // nothing alive to update in place, or it was released meanwhile
            auto result = forceLoad(std::move(arg));
            if(!result)
            {
                return unexpected<std::string>{std::move(result).error()};
            }
            return result.value() != nullptr;
        }

        bool isDefinitionCached(const Definition& def) const noexcept override
        {
            std::scoped_lock const lock{_mutex};
            auto ptr = &def;
            auto const itr = std::ranges::find_if(_resCache,
                                                  [ptr](auto& elm)
            {
                return elm.first.get() == ptr;
            });
            return itr != _resCache.end();
        }

        bool isCached(Argument arg) const noexcept override
        {
            std::scoped_lock const lock{_mutex};
            return _defCache.contains(arg);
        }

        bool isResourceCached(const Resource& res) const noexcept override
        {
            std::scoped_lock const lock{_mutex};
            auto ptr = &res;
            auto const itr = std::ranges::find_if(_resCache,
                                                  [ptr](auto& elm)
            {
                return elm.second.lock().get() == ptr;
            });
            return itr != _resCache.end();
        }

        DefinitionResult loadDefinition(Argument arg, bool force = false) noexcept override
        {
            if(!force)
            {
                if(auto def = getCachedDefinition(arg))
                {
                    return def;
                }
            }
            auto outcome = blockOn(fetchDefinition(std::stop_token{}, arg, force));
            if(!outcome)
            {
                return unexpected<Error>{"task stopped"};
            }
            return std::move(*outcome);
        }

        std::shared_ptr<Resource> getResource(const Definition& def) const noexcept override
        {
            std::scoped_lock const lock{_mutex};
            auto ptr = &def;
            auto const itr = std::ranges::find_if(_resCache,
                                                  [ptr](auto& elm)
            {
                return elm.first.get() == ptr;
            });
            if(itr != _resCache.end())
            {
                return itr->second.lock();
            }
            return nullptr;
        }

        Result loadResource(std::shared_ptr<Definition> def, bool force = false) noexcept override
        {
            if(!force)
            {
                if(auto res = getResource(*def))
                {
                    return res;
                }
            }
            auto result = create(def);
            if(result)
            {
                std::scoped_lock const lock{_mutex};
                _resCache[def] = *result;
            }
            return result;
        }

        DefinitionResult reloadDefinition(const Definition& def) noexcept override
        {
            std::optional<Argument> arg;
            {
                std::scoped_lock const lock{_mutex};
                auto ptr = &def;
                auto const itr = std::ranges::find_if(_defCache,
                                                      [ptr](auto& elm)
                {
                    return elm.second.get() == ptr;
                });
                if(itr == _defCache.end())
                {
                    return unexpected<Error>{"definition not found in cache"};
                }
                arg = itr->first;
            }
            return loadDefinition(*arg, true);
        }

        Result reloadResource(const Definition& def) noexcept override
        {
            std::shared_ptr<Definition> oldDef;
            std::shared_ptr<Resource> res;
            std::optional<Argument> arg;
            {
                std::scoped_lock const lock{_mutex};
                auto ptr = &def;
                auto const itrRes = std::ranges::find_if(_resCache,
                                                         [ptr](auto& elm)
                {
                    return elm.first.get() == ptr;
                });
                if(itrRes == _resCache.end())
                {
                    return nullptr;
                }
                res = itrRes->second.lock();
                if(!res)
                {
                    return nullptr;
                }
                oldDef = itrRes->first;
                auto const itrDef = std::ranges::find_if(_defCache,
                                                         [ptr](auto& elm)
                {
                    return elm.second.get() == ptr;
                });
                if(itrDef == _defCache.end())
                {
                    return unexpected<Error>{"definition not found in cache"};
                }
                arg = itrDef->first;
            }
            auto outcome = blockOn(_defLoader.forceLoadAsync(std::stop_token{}, *arg));
            if(!outcome)
            {
                return unexpected<Error>{"task stopped"};
            }
            if(!*outcome)
            {
                return unexpected<Error>{std::move(*outcome).error()};
            }
            auto const newDef = **outcome;
            auto result = load(*res, newDef);
            if(!result)
            {
                return unexpected<Error>{result.error()};
            }
            std::scoped_lock const lock{_mutex};
            _resCache.erase(oldDef);
            _resCache[newDef] = res;
            _defCache[*arg] = newDef;
            return res;
        }

        std::shared_ptr<Definition> getDefinition(const Resource& res) const noexcept override
        {
            std::scoped_lock const lock{_mutex};
            auto ptr = &res;
            auto const itr = std::ranges::find_if(_resCache,
                                                  [ptr](auto& elm)
            {
                return elm.second.lock().get() == ptr;
            });
            if(itr != _resCache.end())
            {
                return itr->first;
            }
            return nullptr;
        }

        bool releaseCache(Argument arg) noexcept override
        {
            std::scoped_lock const lock{_mutex};
            auto const itr = _defCache.find(arg);
            if(itr == _defCache.end())
            {
                return false;
            }
            auto const def = std::move(itr->second);
            _defCache.erase(itr);
            _resCache.erase(def);
            return true;
        }

        bool releaseResourceCache(const Resource& res) noexcept override
        {
            std::scoped_lock const lock{_mutex};
            auto ptr = &res;
            auto const itr = std::ranges::find_if(_resCache,
                                                  [ptr](auto& elm)
            {
                return elm.second.lock().get() == ptr;
            });
            if(itr == _resCache.end())
            {
                return false;
            }
            _resCache.erase(itr);
            return true;
        }

        bool releaseDefinitionCache(const Definition& def) noexcept override
        {
            std::scoped_lock const lock{_mutex};
            auto ptr = &def;
            auto const itr = std::ranges::find_if(_defCache,
                                                  [ptr](auto& elm)
            {
                return elm.second.get() == ptr;
            });
            auto found = itr != _defCache.end();
            if(found)
            {
                _defCache.erase(itr);
            }
            auto const itr2 = std::ranges::find_if(_resCache,
                                                   [ptr](auto& elm)
            {
                return elm.first.get() == ptr;
            });
            if(itr2 != _resCache.end())
            {
                found = true;
                _resCache.erase(itr2);
            }
            return found;
        }

        void clearCache() noexcept override
        {
            std::scoped_lock const lock{_mutex};
            _defCache.clear();
            _resCache.clear();
        }

        void pruneCache() noexcept override
        {
            std::scoped_lock const lock{_mutex};
            for(auto itr = _resCache.begin(); itr != _resCache.end();)
            {
                if(itr->second.expired())
                {
                    itr = _resCache.erase(itr);
                }
                else
                {
                    ++itr;
                }
            }
            for(auto itr = _defCache.begin(); itr != _defCache.end();)
            {
                if(!_resCache.contains(itr->second))
                {
                    itr = _defCache.erase(itr);
                }
                else
                {
                    ++itr;
                }
            }
        }

      private:
        template <typename Def>
        static std::optional<Result> tryCreate(const Def& def) noexcept
        {
            if constexpr(std::is_move_constructible_v<Resource> && HasStaticDefinitionLoad<Resource, Def>)
            {
                auto result = Resource::load(def);
                if(!result)
                {
                    return unexpected{std::move(result).error()};
                }
                return std::make_shared<Resource>(std::move(*result));
            }
            else if constexpr(std::is_default_constructible_v<Resource> && HasDefinitionLoad<Resource, Def>)
            {
                auto res = std::make_shared<Resource>();
                auto result = res->load(def);
                if(!result)
                {
                    return unexpected{std::move(result).error()};
                }
                return res;
            }
            else if constexpr(std::is_constructible_v<Resource, Def>)
            {
                return std::make_shared<Resource>(def);
            }
            else
            {
                return std::nullopt;
            }
        }

        template <typename Def>
        static std::optional<expected<void, Error>> tryLoad(Resource& res, const Def& def) noexcept
        {
            if constexpr(HasDefinitionLoad<Resource, Def>)
            {
                return res.load(def);
            }
            else if constexpr(std::is_assignable_v<Resource, Def>)
            {
                res = def;
                return expected<void, Error>{};
            }
            else
            {
                return std::nullopt;
            }
        }

        // tries the definition pointer first and then the definition value
        template <typename Fn>
        static auto tryDefinition(const std::shared_ptr<Definition>& def, Fn&& fn) noexcept
        {
            auto result = fn(def);
            if(!result)
            {
                result = fn(*def);
            }
            return result;
        }

      protected:
        virtual Result create(std::shared_ptr<Definition> def) noexcept
        {
            if(!def)
            {
                return unexpected<Error>{"empty definition"};
            }
            if(auto result = tryDefinition(def, [](const auto& d)
            {
                return tryCreate(d);
            }))
            {
                return *result;
            }
            return unexpected<Error>{"could not create resource"};
        }

        virtual expected<void, Error> load(Resource& res, std::shared_ptr<Definition> def) noexcept
        {
            if(!def)
            {
                return unexpected<Error>{"empty definition"};
            }
            if(auto result = tryDefinition(def, [&res](const auto& d)
            {
                return tryLoad(res, d);
            }))
            {
                return *result;
            }
            if constexpr(std::is_move_assignable_v<Resource> || std::is_copy_assignable_v<Resource>)
            {
                auto result = create(def);
                if(!result)
                {
                    return unexpected<Error>{std::move(result).error()};
                }
                if constexpr(std::is_move_assignable_v<Resource>)
                {
                    res = std::move(**result);
                }
                else
                {
                    res = **result;
                }
                return {};
            }
            else
            {
                return unexpected<Error>{"could not load resource"};
            }
        }

      private:
        std::shared_ptr<Definition> getCachedDefinition(const Argument& arg) const noexcept
        {
            std::scoped_lock const lock{_mutex};
            auto const itr = _defCache.find(arg);
            return itr == _defCache.end() ? nullptr : itr->second;
        }

        Task<DefinitionResult> fetchDefinition(std::stop_token stop, Argument arg, bool force) noexcept
        {
            // force reaches the definition loader too, so that chained
            // loaders (e.g. source -> definition -> resource) all reload
            auto defResult = force ? co_await _defLoader.forceLoadAsync(stop, arg)
                                   : co_await _defLoader.loadAsync(stop, arg);
            if(defResult)
            {
                std::scoped_lock const lock{_mutex};
                auto& cached = _defCache[arg];
                if(cached && cached != defResult.value())
                {
                    // the replaced definition no longer has a live resource to track
                    auto const itr = _resCache.find(cached);
                    if(itr != _resCache.end() && itr->second.expired())
                    {
                        _resCache.erase(itr);
                    }
                }
                cached = defResult.value();
            }
            co_return defResult;
        }

        DefinitionLoader& _defLoader;
        AsyncObserver<Argument> _pending;
        mutable std::mutex _mutex;
        std::unordered_map<Argument, std::shared_ptr<Definition>> _defCache;
        std::unordered_map<std::shared_ptr<Definition>, std::weak_ptr<Resource>> _resCache;
    };

    template <typename Interface>
    class DARMOK_EXPORT MultiFromDefinitionLoader final : public MultiCachedLoader<Interface>
    {
      public:
        using Definition = Interface::Definition;
        using Resource = Interface::Resource;
        using Result = Interface::Result;
        using DefinitionResult = Interface::DefinitionResult;
        using Error = Interface::Error;
        using Base = MultiCachedLoader<Interface>;

        template <typename... Args>
        MultiFromDefinitionLoader(Args&... loaders) noexcept
            : Base(loaders...)
        {
        }

        [[nodiscard]] bool isDefinitionCached(const Definition& def) const noexcept override
        {
            auto cached = false;
            for(auto& [loader, exts] : Base::_loaders)
            {
                if(loader.get().isDefinitionCached(def))
                {
                    cached = true;
                }
            }
            return cached;
        }

        [[nodiscard]] std::shared_ptr<Definition> getDefinition(const Resource& res) const noexcept override
        {
            for(auto& [loader, exts] : Base::_loaders)
            {
                if(auto def = loader.get().getDefinition(res))
                {
                    return def;
                }
            }
            return nullptr;
        }

        [[nodiscard]] std::shared_ptr<Resource> getResource(const Definition& def) const noexcept override
        {
            for(auto& [loader, exts] : Base::_loaders)
            {
                if(auto res = loader.get().getResource(def))
                {
                    return res;
                }
            }
            return nullptr;
        }

        Result loadResource(std::shared_ptr<Definition> def, bool force = false) noexcept override
        {
            for(auto& [loader, exts] : Base::_loaders)
            {
                if(auto res = loader.get().loadResource(def, force))
                {
                    return res;
                }
            }
            return unexpected<Error>{"no loaders found"};
        }

        Result reloadResource(const Definition& def) noexcept override
        {
            std::vector<std::string> errors;
            auto handled = false;
            for(auto& [loader, exts] : Base::_loaders)
            {
                auto result = loader.get().reloadResource(def);
                if(!result)
                {
                    errors.push_back(std::move(result).error());
                    continue;
                }
                if(*result)
                {
                    return result;
                }
                handled = true;
            }
            if(!errors.empty())
            {
                return unexpected<Error>{StringUtils::joinErrors(errors)};
            }
            if(handled)
            {
                return nullptr;
            }
            return unexpected<Error>{"no loaders found"};
        }

        DefinitionResult reloadDefinition(const Definition& def) noexcept override
        {
            for(auto& [loader, exts] : Base::_loaders)
            {
                if(auto res = loader.get().reloadDefinition(def))
                {
                    return res;
                }
            }
            return unexpected<Error>{"no loaders found"};
        }

        DefinitionResult loadDefinition(std::filesystem::path path, bool force = false) noexcept override
        {
            std::vector<std::string> errors;
            for(auto const loader : Base::getLoaders(path))
            {
                auto result = loader.get().loadDefinition(path, force);
                if(result)
                {
                    return result;
                }
                errors.push_back(result.error());
            }
            return unexpected{StringUtils::joinErrors(errors)};
        }

        bool releaseDefinitionCache(const Definition& def) noexcept override
        {
            for(auto& [loader, exts] : Base::_loaders)
            {
                if(loader.get().releaseDefinitionCache(def))
                {
                    return true;
                }
            }
            return false;
        }
    };
} // namespace darmok
