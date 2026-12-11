#include "NativeApi.h"

#include <array>
#include <iostream>
#include <string>

namespace {
bool check(bool condition, const char* message)
{
    if (!condition) {
        std::cerr << message << '\n';
        return false;
    }
    return true;
}

std::string readResult(const std::array<uint8_t, 256>& buffer, size_t required)
{
    return std::string(
        reinterpret_cast<const char*>(buffer.data()),
        required - 1);
}
}

int main()
{
    const uint8_t expression[] = {'x', '^', '2'};
    size_t required = 0;
    auto status = math_engine_differentiate(
        expression,
        sizeof(expression),
        'x',
        nullptr,
        0,
        &required);

    if (!check(status == MATH_ENGINE_BUFFER_TOO_SMALL, "Expected a size query.") ||
        !check(required > 1, "Expected a non-empty derivative.")) {
        return 1;
    }

    std::array<uint8_t, 256> output{};
    status = math_engine_differentiate(
        expression,
        sizeof(expression),
        'x',
        output.data(),
        output.size(),
        &required);

    if (!check(status == MATH_ENGINE_SUCCESS, "Differentiating x^2 should succeed.") ||
        !check(readResult(output, required).find("x^(2-1)") != std::string::npos,
               "Unexpected derivative for x^2.")) {
        return 1;
    }

    const uint8_t invalidExpression[] = {'x', '+'};
    status = math_engine_differentiate(
        invalidExpression,
        sizeof(invalidExpression),
        'x',
        output.data(),
        output.size(),
        &required);

    if (!check(status == MATH_ENGINE_PARSE_ERROR, "Malformed input should return a parse error.") ||
        !check(readResult(output, required).find("Missing operand") != std::string::npos,
               "Parse errors should include a useful message.")) {
        return 1;
    }

    const uint8_t unsupportedExpression[] = {'x', '^', 'x'};
    status = math_engine_differentiate(
        unsupportedExpression,
        sizeof(unsupportedExpression),
        'x',
        output.data(),
        output.size(),
        &required);

    if (!check(status == MATH_ENGINE_UNSUPPORTED_OPERATION,
               "Unsupported derivatives should have a distinct status.")) {
        return 1;
    }

    return 0;
}
