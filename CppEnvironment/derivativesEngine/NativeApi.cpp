#include "NativeApi.h"

#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>

#include "DifferentiationEngine.h"
#include "FunctionParser.h"
#include "FunctionUnparser.h"

namespace {
constexpr size_t MaxExpressionBytes = 4096;

MathEngineStatus writeResult(
    const std::string& value,
    MathEngineStatus resultStatus,
    uint8_t* result,
    size_t resultCapacity,
    size_t* resultRequired)
{
    if (resultRequired == nullptr) {
        return MATH_ENGINE_INVALID_ARGUMENT;
    }

    *resultRequired = value.size() + 1;
    if (result == nullptr || resultCapacity < *resultRequired) {
        return MATH_ENGINE_BUFFER_TOO_SMALL;
    }

    std::memcpy(result, value.c_str(), *resultRequired);
    return resultStatus;
}

VariableIdentifier parseVariable(uint8_t variable)
{
    switch (variable) {
        case 'x': return VariableIdentifier::X;
        case 'y': return VariableIdentifier::Y;
        case 'z': return VariableIdentifier::Z;
        case 'u': return VariableIdentifier::U;
        default: throw std::invalid_argument("Variable must be x, y, z, or u.");
    }
}

MathEngineStatus differentiateImpl(
    const uint8_t* expressionUtf8,
    size_t expressionLength,
    uint8_t variable,
    uint8_t* resultUtf8,
    size_t resultCapacity,
    size_t* resultRequired)
{
    if (resultRequired == nullptr) {
        return MATH_ENGINE_INVALID_ARGUMENT;
    }

    if (expressionUtf8 == nullptr || expressionLength == 0) {
        return writeResult(
            "Expression cannot be empty.",
            MATH_ENGINE_INVALID_ARGUMENT,
            resultUtf8,
            resultCapacity,
            resultRequired);
    }

    if (expressionLength > MaxExpressionBytes) {
        return writeResult(
            "Expression exceeds the 4096-byte limit.",
            MATH_ENGINE_INVALID_ARGUMENT,
            resultUtf8,
            resultCapacity,
            resultRequired);
    }

    try {
        const auto differentiationVariable = parseVariable(variable);
        const std::string source(
            reinterpret_cast<const char*>(expressionUtf8),
            expressionLength);

        std::unique_ptr<Node> expression;
        try {
            Parser parser(source);
            expression = parser.getAST();
        } catch (const std::exception& error) {
            return writeResult(
                error.what(),
                MATH_ENGINE_PARSE_ERROR,
                resultUtf8,
                resultCapacity,
                resultRequired);
        }

        if (!expression) {
            return writeResult(
                "Expression could not be parsed.",
                MATH_ENGINE_PARSE_ERROR,
                resultUtf8,
                resultCapacity,
                resultRequired);
        }

        try {
            Differentiator differentiator;
            auto derivative = differentiator.differentiate(
                expression.get(),
                differentiationVariable);
            return writeResult(
                ASTPrinter::unparse(derivative.get()),
                MATH_ENGINE_SUCCESS,
                resultUtf8,
                resultCapacity,
                resultRequired);
        } catch (const std::exception& error) {
            return writeResult(
                error.what(),
                MATH_ENGINE_UNSUPPORTED_OPERATION,
                resultUtf8,
                resultCapacity,
                resultRequired);
        }
    } catch (const std::invalid_argument& error) {
        return writeResult(
            error.what(),
            MATH_ENGINE_INVALID_ARGUMENT,
            resultUtf8,
            resultCapacity,
            resultRequired);
    } catch (const std::exception& error) {
        return writeResult(
            error.what(),
            MATH_ENGINE_INTERNAL_ERROR,
            resultUtf8,
            resultCapacity,
            resultRequired);
    } catch (...) {
        return writeResult(
            "Unexpected native engine failure.",
            MATH_ENGINE_INTERNAL_ERROR,
            resultUtf8,
            resultCapacity,
            resultRequired);
    }
}
}

extern "C" MATH_ENGINE_API MathEngineStatus math_engine_differentiate(
    const uint8_t* expressionUtf8,
    size_t expressionLength,
    uint8_t variable,
    uint8_t* resultUtf8,
    size_t resultCapacity,
    size_t* resultRequired)
{
    if (resultRequired == nullptr) {
        return MATH_ENGINE_INVALID_ARGUMENT;
    }

    try {
        return differentiateImpl(
            expressionUtf8,
            expressionLength,
            variable,
            resultUtf8,
            resultCapacity,
            resultRequired);
    } catch (...) {
        *resultRequired = 0;
        return MATH_ENGINE_INTERNAL_ERROR;
    }
}
