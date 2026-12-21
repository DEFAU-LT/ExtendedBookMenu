#include "Test.h"

int main()
{
    for (const auto& c : test::Registry()) {
        const int before = test::Failures();
        c.fn();
        std::cout << (test::Failures() == before ? "  ok   " : "  FAIL ") << c.name << "\n";
    }
    std::cout << test::Registry().size() << " tests, " << test::Failures() << " failed checks\n";
    return test::Failures() == 0 ? 0 : 1;
}
