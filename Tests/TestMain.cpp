#include "TestHarness.h"

namespace mkdub::test
{

std::vector<TestCase>& registry()
{
    static std::vector<TestCase> cases;
    return cases;
}

namespace
{
    int failureCount = 0;
    const char* activeTest = "";
}

void reportFailure (const char* file, int line, const std::string& message)
{
    ++failureCount;
    std::printf ("  [FAIL] %s\n         %s (%s:%d)\n", activeTest, message.c_str(),
                 file != nullptr && file[0] != '\0' ? file : "?", line);
}

int failureTotal()
{
    return failureCount;
}

} // namespace mkdub::test

int main()
{
    using namespace mkdub::test;

    std::printf ("MK Dub Machine DSP tests\n");
    std::printf ("========================\n");

    int passed = 0;

    for (const auto& test : registry())
    {
        activeTest = test.name;
        const int before = failureTotal();

        test.fn();

        if (failureTotal() == before)
        {
            std::printf ("  [ ok ] %s\n", test.name);
            ++passed;
        }
    }

    std::printf ("------------------------\n");
    std::printf ("%d/%d tests passed, %d failure(s)\n", passed, (int) registry().size(),
                 failureTotal());

    return failureTotal() == 0 ? 0 : 1;
}
