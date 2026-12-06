//
// Created by Zhongwen Wang on 2023/12/14.
//

#include "DefineTest.h"

#include <list>
#include <memory>
#include <string>
#include <vector>

#include "TestBeanClass.h"
#include "boost/describe.hpp"
#include "boost/hana.hpp"
#include "summer/Summer.h"

using namespace summer::bean::traits;
using namespace NormalCase;

void DefineTest::SetUp() {}

void DefineTest::TearDown() {}

class TestA : public A {
  public:
    INJECT_CONSTRUCTOR(TestA, (int a, std::string b, char c)) {}

  private:
    BOOST_DESCRIBE_CLASS(TestA, (A), (), (), ())
};

TEST_F(DefineTest, test_traits) {
    using TestATrait = summer::bean::define::BeanResolver<CImpl>;
    std::cout << boost::core::demangle(typeid(TestATrait::ImplementOf).name()) << std::endl;
    std::cout << boost::core::demangle(typeid(TestATrait::DependOn).name()) << std::endl;
}

TEST_F(DefineTest, test_arg_type_traits) {
    using Type0 = ArgTypeTraits<int>::type;
    using Type2 = ArgTypeTraits<std::shared_ptr<int>>::type;
    using Type3 = ArgTypeTraits<std::unique_ptr<int>>::type;
    using Type4 = ArgTypeTraits<std::list<std::shared_ptr<int>>>::type;
    using Type5 = ArgTypeTraits<std::vector<std::unique_ptr<int>>>::type;

    std::cout << boost::core::demangle(typeid(Type0).name()) << std::endl;
    std::cout << boost::core::demangle(typeid(Type2).name()) << std::endl;
    std::cout << boost::core::demangle(typeid(Type3).name()) << std::endl;
    std::cout << boost::core::demangle(typeid(Type4).name()) << std::endl;
    std::cout << boost::core::demangle(typeid(Type5).name()) << std::endl;
}

TEST_F(DefineTest, test_injection_argument_validation) {
    static_assert(IsSupportedInjectionArgument<std::shared_ptr<A>>::value);
    static_assert(IsSupportedInjectionArgument<const std::shared_ptr<A>&>::value);
    static_assert(IsSupportedInjectionArgument<std::unique_ptr<A>>::value);
    static_assert(IsSupportedInjectionArgument<std::list<std::shared_ptr<A>>>::value);
    static_assert(IsSupportedInjectionArgument<const std::list<std::shared_ptr<A>>&>::value);
    static_assert(IsSupportedInjectionArgument<std::vector<std::shared_ptr<A>>>::value);

    static_assert(!IsSupportedInjectionArgument<A*>::value);
    static_assert(!IsSupportedInjectionArgument<const A*>::value);
    static_assert(!IsSupportedInjectionArgument<A&>::value);
    static_assert(!IsSupportedInjectionArgument<const A&>::value);
    static_assert(!IsSupportedInjectionArgument<std::shared_ptr<A>&>::value);
    static_assert(!IsSupportedInjectionArgument<const std::unique_ptr<A>&>::value);
    static_assert(!IsSupportedInjectionArgument<std::list<A*>>::value);
    static_assert(!IsSupportedInjectionArgument<std::vector<A*>>::value);

    EXPECT_TRUE(true);
}
