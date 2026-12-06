/*
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef SUMMER_BEAN_CONSTRUCTOR
#define SUMMER_BEAN_CONSTRUCTOR

#include <functional>
#include <list>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#include "boost/hana.hpp"
#include "summer/bean/Traits.h"

namespace summer::bean::constructor {
namespace hana = boost::hana;

namespace detail {
template <typename>
inline constexpr bool AlwaysFalse = false;

// Declared only; used in branches guarded by static_assert failures.
template <typename T>
T Unreachable();
}  // namespace detail

template <typename BeanType, typename CreatorFunc>
class BeanCreator;

template <typename BeanType>
class BeanCreator<BeanType, std::function<std::shared_ptr<BeanType>()>> {
  public:
    explicit BeanCreator(std::function<std::shared_ptr<BeanType>()> creator)
        : m_creator(std::move(creator)), m_sharedInstance(nullptr) {}

    std::shared_ptr<BeanType> GetShared() {
        if (m_sharedInstance == nullptr) {
            m_sharedInstance = std::shared_ptr<BeanType>(m_creator());
            if (m_sharedInstance == nullptr) {
                throw std::runtime_error("Failed to create shared instance.");
            }
        }
        return m_sharedInstance;
    }

    template <typename T = BeanType>
    std::unique_ptr<BeanType> GetUnique() {
        static_assert(detail::AlwaysFalse<T>,
                      "GetUnique() is not supported for a bean created by a shared_ptr-returning "
                      "factory. Use GetShared(), or make the factory return std::unique_ptr.");
        return nullptr;
    }

    void Reset() {
        m_sharedInstance.reset();
    }

  private:
    std::function<std::shared_ptr<BeanType>()> m_creator;
    std::shared_ptr<BeanType> m_sharedInstance;
};

template <typename BeanType>
class BeanCreator<BeanType, std::function<std::unique_ptr<BeanType>()>> {
  public:
    explicit BeanCreator(std::function<std::unique_ptr<BeanType>()> creator)
        : m_creator(std::move(creator)), m_sharedInstance(nullptr) {}

    std::shared_ptr<BeanType> GetShared() {
        if (m_sharedInstance == nullptr) {
            m_sharedInstance = std::shared_ptr<BeanType>(m_creator());
            if (m_sharedInstance == nullptr) {
                throw std::runtime_error("Failed to create shared instance.");
            }
        }
        return m_sharedInstance;
    }

    std::unique_ptr<BeanType> GetUnique() {
        auto ptr = m_creator();
        if (ptr == nullptr) {
            throw std::runtime_error("Failed to create unique instance.");
        }
        return std::move(ptr);
    }

    void Reset() {
        m_sharedInstance.reset();
    }

  private:
    std::function<std::unique_ptr<BeanType>()> m_creator;
    std::shared_ptr<BeanType> m_sharedInstance;
};

template <typename BeanType>
class BeanCreator<BeanType, std::function<BeanType*()>> {
  public:
    explicit BeanCreator(std::function<BeanType*()> creator)
        : m_creator(std::move(creator)), m_sharedInstance(nullptr) {}

    std::shared_ptr<BeanType> GetShared() {
        if (m_sharedInstance == nullptr) {
            m_sharedInstance = std::shared_ptr<BeanType>(m_creator());
            if (m_sharedInstance == nullptr) {
                throw std::runtime_error("Failed to create shared instance.");
            }
        }
        return m_sharedInstance;
    }

    std::unique_ptr<BeanType> GetUnique() {
        auto* ptr = m_creator();
        if (ptr == nullptr) {
            throw std::runtime_error("Failed to create unique instance.");
        }
        return std::unique_ptr<BeanType>(ptr);
    }

    void Reset() {
        m_sharedInstance.reset();
    }

  private:
    std::function<BeanType*()> m_creator;
    std::shared_ptr<BeanType> m_sharedInstance;
};

template <typename ArgType>
struct SingletonInvokerHelper {
    template <typename BeanResolvers, typename CreatorMap>
    static constexpr std::shared_ptr<ArgType> Invoke(BeanResolvers&& resolvers,
                                                     CreatorMap&& creatorMap) {
        static_assert(decltype(hana::size(std::declval<BeanResolvers>()))::value == 1,
                      "Expected exactly one bean for this injection. If multiple beans implement "
                      "the type, inject std::list or std::vector; if none does, register one.");
        auto resolver = resolvers[hana::size_c<0>];
        auto creator = creatorMap[resolver];
        return creator->GetShared();
    }
};

template <typename ArgType>
struct BeanCreatorInvoker {
    template <typename BeanResolvers, typename CreatorMap>
    static constexpr ArgType Invoke(BeanResolvers&& resolvers, CreatorMap&& creatorMap) {
        return *SingletonInvokerHelper<ArgType>::Invoke(std::forward<BeanResolvers>(resolvers),
                                                        std::forward<CreatorMap>(creatorMap));
    }
};

template <typename ArgType>
struct BeanCreatorInvoker<const ArgType> {
    template <typename BeanResolvers, typename CreatorMap>
    static constexpr ArgType Invoke(BeanResolvers&& resolvers, CreatorMap&& creatorMap) {
        return BeanCreatorInvoker<ArgType>::Invoke(std::forward<BeanResolvers>(resolvers),
                                                   std::forward<CreatorMap>(creatorMap));
    }
};

template <typename ArgType>
struct BeanCreatorInvoker<ArgType&> {
    template <typename BeanResolvers, typename CreatorMap>
    static constexpr auto Invoke(BeanResolvers&& resolvers, CreatorMap&& creatorMap) {
        static_assert(
            traits::IsSupportedInjectionArgument<ArgType&>::value,
            "Unsupported reference injection: only const references to std::shared_ptr, "
            "std::list, or std::vector are allowed. References to beans and non-const "
            "references are not supported.");
        if constexpr (traits::IsSupportedInjectionArgument<ArgType&>::value) {
            return BeanCreatorInvoker<ArgType>::Invoke(std::forward<BeanResolvers>(resolvers),
                                                       std::forward<CreatorMap>(creatorMap));
        } else {
            return detail::Unreachable<ArgType&>();
        }
    }
};

template <typename ArgType>
struct BeanCreatorInvoker<ArgType*> {
    template <typename BeanResolvers, typename CreatorMap>
    static constexpr ArgType* Invoke(BeanResolvers&&, CreatorMap&&) {
        static_assert(detail::AlwaysFalse<ArgType>,
                      "Raw pointer injection is not supported. Use std::shared_ptr<T>, "
                      "std::unique_ptr<T>, std::list<...>, or std::vector<...>.");
        return nullptr;
    }
};

template <typename ArgType>
struct BeanCreatorInvoker<std::shared_ptr<ArgType>> {
    template <typename BeanResolvers, typename CreatorMap>
    static constexpr std::shared_ptr<ArgType> Invoke(BeanResolvers&& resolvers,
                                                     CreatorMap&& creatorMap) {
        return SingletonInvokerHelper<ArgType>::Invoke(std::forward<BeanResolvers>(resolvers),
                                                       std::forward<CreatorMap>(creatorMap));
    }
};

template <typename ArgType>
struct BeanCreatorInvoker<std::unique_ptr<ArgType>> {
    template <typename BeanResolvers, typename CreatorMap>
    static constexpr std::unique_ptr<ArgType> Invoke(BeanResolvers&& resolvers,
                                                     CreatorMap&& creatorMap) {
        static_assert(decltype(hana::size(std::declval<BeanResolvers>()))::value == 1,
                      "Expected exactly one bean for this injection. If multiple beans implement "
                      "the type, inject std::list or std::vector; if none does, register one.");
        auto resolver = resolvers[hana::size_c<0>];
        auto creator = creatorMap[resolver];
        return creator->GetUnique();
    }
};

template <typename ArgType>
struct BeanCreatorInvoker<std::list<ArgType>> {
    template <typename BeanResolvers, typename CreatorMap>
    static constexpr std::list<ArgType> Invoke(BeanResolvers&& resolvers, CreatorMap&& creatorMap) {
        std::list<ArgType> result;
        hana::for_each(std::forward<BeanResolvers>(resolvers), [&](auto&& resolver) {
            auto instance = BeanCreatorInvoker<ArgType>::Invoke(
                hana::make_tuple(resolver), std::forward<CreatorMap>(creatorMap));
            result.push_back(std::move(instance));
        });
        return result;
    }
};

template <typename ArgType>
struct BeanCreatorInvoker<std::vector<ArgType>> {
    template <typename BeanResolvers, typename CreatorMap>
    static constexpr std::vector<ArgType> Invoke(BeanResolvers&& resolvers,
                                                 CreatorMap&& creatorMap) {
        std::vector<ArgType> result;
        hana::for_each(std::forward<BeanResolvers>(resolvers), [&](auto&& resolver) {
            auto instance = BeanCreatorInvoker<ArgType>::Invoke(
                hana::make_tuple(resolver), std::forward<CreatorMap>(creatorMap));
            result.push_back(std::move(instance));
        });
        return result;
    }
};
}  // namespace summer::bean::constructor

#endif /* SUMMER_BEAN_CONSTRUCTOR */
