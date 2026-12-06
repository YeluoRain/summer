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

#ifndef SUMMER_BEAN_DEFINE
#define SUMMER_BEAN_DEFINE

#include <memory>

#include "summer/bean/Traits.h"
#include "summer/dag/GraphOperation.h"

#define INJECT_UNPACK(...) __VA_ARGS__

#define INJECT_CONSTRUCTOR(_class, _params)                  \
    static _class* _InjectedFactory(INJECT_UNPACK _params) { \
        return nullptr;                                      \
    }                                                        \
    using FactortMethodType = decltype(_InjectedFactory);    \
    _class(INJECT_UNPACK _params)

#define INJECT_EXPLICIT_CONSTRUCTOR(_class, _params)         \
    static _class* _InjectedFactory(INJECT_UNPACK _params) { \
        return nullptr;                                      \
    }                                                        \
    using FactortMethodType = decltype(_InjectedFactory);    \
    explicit _class(INJECT_UNPACK _params)

namespace summer::bean::define {
using namespace boost;

namespace detail {
template <typename T>
struct BeanResolverHelper {
    using FuncTraits = traits::ConstructorTraits<T>;

    constexpr static auto ImplementOf = [] {
        using RetType = typename decltype(hana::typeid_(FuncTraits::RET_TYPE))::type;
        using RawRetType = typename traits::ArgTypeTraits<RetType>::type;
        return dag::operation::GetDerivedBase<RawRetType>::Bases;
    }();
    constexpr static auto DependOn = [] {
        auto argTypes = FuncTraits::ARG_TYPES;
        return hana::transform(argTypes, [](auto&& argType) {
            using ArgType = typename decltype(hana::typeid_(argType))::type;
            static_assert(
                traits::IsSupportedInjectionArgument<ArgType>::value,
                "Unsupported injection parameter: raw pointers (T*), non-const references, "
                "and references to beans (T&, const T&) are not supported. Use "
                "std::shared_ptr<T>, std::unique_ptr<T>, std::list<...>, or "
                "std::vector<...>; const references to std::shared_ptr, std::list, or "
                "std::vector are allowed.");
            return hana::type_c<typename traits::ArgTypeTraits<ArgType>::type>;
        });
    }();

    constexpr static auto Args = FuncTraits::ARG_TYPES;
};

template <typename T, typename Enable = void>
struct BeanResolverImpl {
    using BeanType = T;
};
template <typename T>
struct BeanResolverImpl<T, std::enable_if_t<describe::has_describe_bases<T>::value>>
    : BeanResolverHelper<typename T::FactortMethodType> {
    using BeanType = T;
};

template <typename T>
struct BeanResolverImpl<T, std::enable_if_t<traits::IsCreatorWrapper<T>::value>>
    : BeanResolverHelper<decltype(T::Creator)> {
    using BeanType = typename traits::ConstructorTraits<decltype(T::Creator)>::RetType;
};

template <typename T>
struct BeanResolverImpl<T, std::enable_if_t<!describe::has_describe_bases<T>::value &&
                                            !traits::IsCreatorWrapper<T>::value &&
                                            std::is_default_constructible_v<T>>> {
    using BeanType = T;
    constexpr static auto ImplementOf = boost::hana::make_tuple();
    constexpr static auto DependOn = boost::hana::make_tuple();
    constexpr static auto Args = boost::hana::make_tuple();
};
}  // namespace detail

template <typename T>
struct BeanResolver : detail::BeanResolverImpl<T> {
    using Type = T;
    using BeanType = typename detail::BeanResolverImpl<T>::BeanType;
    constexpr static auto ImplementOf = detail::BeanResolverImpl<T>::ImplementOf;
    constexpr static auto DependOn = detail::BeanResolverImpl<T>::DependOn;
    constexpr static auto Args = detail::BeanResolverImpl<T>::Args;
};
}  // namespace summer::bean::define

#endif /* SUMMER_BEAN_DEFINE */
