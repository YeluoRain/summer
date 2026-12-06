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

#ifndef SUMMER_DAG_VERTEX
#define SUMMER_DAG_VERTEX

#include "summer/bean/Define.h"
#include "summer/dag/GraphOperation.h"
#include "summer/util/Print.h"

namespace summer::dag::operation {
namespace hana = boost::hana;

struct Vertex {
    static constexpr auto ToVertex = [](auto&& bean) {
        using namespace boost;
        using BeanType = typename decltype(hana::typeid_(bean))::type;
        return hana::type_c<dag::graph::Vertex<bean::define::BeanResolver<BeanType>>>;
    };

    static constexpr auto ToVertexes = [](auto&& beans) {
        return boost::hana::transform(beans, ToVertex);
    };

    static constexpr auto ToBeanResolver = [](auto&& vertex) {
        using namespace boost;
        using VertexType = typename decltype(hana::typeid_(vertex))::type;
        return hana::type_c<typename VertexType::NodeType>;
    };

    static constexpr auto ToBeans = [](auto&& vertexes) {
        return boost::hana::transform(vertexes, ToBeanResolver);
    };

    static constexpr auto GetIndependentBeans = [](auto&& vertexes) {
        return hana::filter(vertexes, [](const auto& vertex) {
            using VertexType = typename decltype(hana::typeid_(vertex))::type;
            return VertexType::OutDegree == hana::size_c<0>;
        });
    };

    static constexpr auto GetAllParents = [](auto&& beans) {
        // allParents, lefts
        auto allParentsContext = hana::make_tuple(hana::make_tuple(), beans);
        auto result = hana::while_(
            [](auto&& context) {
                auto lefts = hana::at(context, hana::size_c<1>);
                return hana::greater(hana::size(lefts), hana::size_c<0>);
            },
            allParentsContext,
            [](auto&& context) {
                auto allParents = hana::at(context, hana::size_c<0>);
                auto lefts = hana::at(context, hana::size_c<1>);
                auto nextParents = util::collection::tuple::Merge(allParents, lefts);
                auto leftParents = hana::transform(lefts, [](auto&& left) {
                    using Type = typename decltype(hana::typeid_(left))::type;
                    return GetDerivedBase<Type>::Bases;
                });
                auto nextLefts = hana::unpack(leftParents, util::collection::tuple::Merge);
                return hana::make_tuple(nextParents, nextLefts);
            });
        return hana::at(result, hana::size_c<0>);
    };

    static constexpr auto RemoveVertexDependency = [](auto&& vertexes, auto&& beans) {
        auto getImplemented = [](const auto& bean) {
            using VertexType = typename decltype(hana::typeid_(bean))::type;
            return VertexType::InList;
        };
        auto IndependentTypes =
            hana::unpack(beans, util::collection::tuple::Merge ^ hana::on ^ getImplemented);
        using IndependentTypesTuple = decltype(IndependentTypes);
        // Only rebuild vertices whose dependency list actually changes. This
        // avoids instantiating a new resolver type for every remaining vertex
        // at every topological-sort step on sparse graphs.
        auto removeDependency = [](const auto& vertex) {
            using VertexType = typename decltype(hana::typeid_(vertex))::type;
            using OutList = decltype(VertexType::OutList);
            auto dependsOnIndependent = [](const auto& dependency) {
                return hana::contains(IndependentTypesTuple{}, dependency);
            };
            constexpr bool DependsOnIndependent =
                hana::value(hana::any_of(OutList{}, dependsOnIndependent));
            if constexpr (DependsOnIndependent) {
                using NewBeanResolver =
                    ChangeableBeanResolver<typename VertexType::NodeType, IndependentTypesTuple>;
                return hana::type_c<graph::Vertex<NewBeanResolver>>;
            } else {
                return hana::type_c<VertexType>;
            }
        };
        return hana::unpack(vertexes, hana::make_tuple ^ hana::on ^ removeDependency);
    };

    static constexpr auto CheckHasIndependentBeans = [](auto&& vertexes) {
        return hana::any_of(vertexes, [](const auto& vertex) {
            using VertexType = typename decltype(hana::typeid_(vertex))::type;
            return VertexType::OutDegree == hana::size_c<0>;
        });
    };

    static constexpr auto GetBeansInOrder = [](auto&& vertexs) {
        using namespace boost;
        auto summerContext = hana::make_tuple(hana::make_tuple(), hana::true_c, vertexs);
        auto context = hana::while_(
            [](const auto& context0) {
                auto vertexes = hana::at(context0, hana::int_c<2>);
                auto checkResult = hana::at(context0, hana::int_c<1>);
                return hana::and_(checkResult,
                                  hana::greater(hana::size(vertexes), hana::size_c<0>));
            },
            summerContext,
            [&](const auto& context0) {
                // 第一个参数为独立点列表，有序
                auto independentVertexes = hana::at(context0, hana::int_c<0>);
                // 第三个为剩下的点
                auto vertexes = hana::at(context0, hana::int_c<2>);
                auto partitioned = hana::partition(vertexes, [](const auto& vertex) {
                    using VertexType = typename decltype(hana::typeid_(vertex))::type;
                    return VertexType::OutDegree == hana::size_c<0>;
                });
                auto curIndependentVertexes = hana::first(partitioned);
                auto restVertexes = hana::second(partitioned);
                auto checkResult =
                    hana::greater(hana::size(curIndependentVertexes), hana::size_c<0>);
                if constexpr (hana::not_(checkResult)) {
                    // Compute this only on the error path so valid graphs do not pay
                    // for flattening every InList.
                    auto allImplementedTypes = util::collection::tuple::RemoveDuplicates(
                        hana::flatten(hana::transform(vertexs, [](const auto& vertex) {
                            using VertexType = typename decltype(hana::typeid_(vertex))::type;
                            return VertexType::InList;
                        })));
                    auto remainingDependencies = util::collection::tuple::RemoveDuplicates(
                        hana::flatten(hana::transform(vertexes, [](const auto& vertex) {
                            using VertexType = typename decltype(hana::typeid_(vertex))::type;
                            return VertexType::OutList;
                        })));
                    auto missingBeans = hana::remove_if(
                        remainingDependencies, [&](const auto& bean) {
                            return hana::contains(allImplementedTypes, bean);
                        });
                    if constexpr (decltype(hana::size(missingBeans))::value > 0) {
                        util::print::MissingBeanError<decltype(missingBeans)>::Print();
                    } else {
                        auto cycleBeans = hana::transform(vertexes, [](const auto& vertex) {
                            using VertexType = typename decltype(hana::typeid_(vertex))::type;
                            return hana::type_c<typename VertexType::BeanType>;
                        });
                        util::print::CircularDependencyError<decltype(cycleBeans)>::Print();
                    }
                    // The static_assert above always fails; returning a distinct state
                    // keeps while_ well-formed without instantiating the rest of the
                    // topological-sort step.
                    return hana::make_tuple(independentVertexes, hana::false_c, vertexes);
                } else {
                    auto nextIndependentVertexes =
                        hana::concat(independentVertexes, curIndependentVertexes);
                    auto nextVertexes = RemoveVertexDependency(restVertexes, curIndependentVertexes);
                    return hana::make_tuple(nextIndependentVertexes, checkResult, nextVertexes);
                }
            });
        return hana::at(context, hana::int_c<0>);
    };
};
}  // namespace summer::dag::operation

#endif /* SUMMER_DAG_VERTEX */
