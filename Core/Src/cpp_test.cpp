#include "cpp_test.h"
#include <cstdio>

namespace {

class Calculator {
public:
    Calculator() : _acc(0) {}

    int add(int a, int b) {
        int r = a + b;
        _acc += r;
        return r;
    }

    int sub(int a, int b) {
        int r = a - b;
        _acc += r;
        return r;
    }

    int accumulator() const { return _acc; }

private:
    int _acc;
};

static Calculator s_calc;

} // anonymous namespace

int cpp_test_add(int a, int b)
{
    return s_calc.add(a, b);
}

int cpp_test_sub(int a, int b)
{
    return s_calc.sub(a, b);
}

void cpp_test_run(void)
{
    int sum = cpp_test_add(10, 20);
    int diff = cpp_test_sub(50, 15);
    printf("C++ OK: add(10,20)=%d, sub(50,15)=%d, acc=%d\r\n",
           sum, diff, s_calc.accumulator());
}
