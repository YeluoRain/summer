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

#ifndef SUMMER_UTIL_PRINT
#define SUMMER_UTIL_PRINT

#include <type_traits>
#include <typeinfo>

#include "boost/core/demangle.hpp"

namespace summer::util::print {

static constexpr auto ToString = [](const auto& item) {
    using T = typename std::decay_t<decltype(item)>;
    return boost::core::demangle(typeid(T).name());
};

template <typename T>
struct ErrorAssert : std::false_type {};

template <typename Missing>
struct MissingBeanError {
    static void Print() {
        static_assert(
            ErrorAssert<Missing>::value,
            "Missing bean dependency detected. The missing type(s) are shown in the template "
            "argument of this error. Register a bean implementing them, or remove the dependency.");
    }
};

template <typename Cycle>
struct CircularDependencyError {
    static void Print() {
        static_assert(
            ErrorAssert<Cycle>::value,
            "Circular dependency detected. The bean type(s) participating in the cycle are shown "
            "in the template argument of this error.");
    }
};

}  // namespace summer::util::print

#endif  // PRINT_H