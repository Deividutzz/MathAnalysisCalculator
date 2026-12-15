#include "NativeApi.h"
#include "ExpressionHandler.h"

#include <array>
#include <cmath>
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
    auto simplifyExpression = [](const std::string& source) {
        Parser parser(source);
        auto tree = parser.getAST();
        Simplifier simplifier;
        auto normalized = simplifier.simplify(tree.get());
        return ASTPrinter::unparse(normalized.get());
    };

    if (!check(simplifyExpression("x+x") == "2*x",
               "Like additive terms should combine.") ||
        !check(simplifyExpression("2*x+3*x") == "5*x",
               "Like terms with numeric coefficients should combine.") ||
        !check(simplifyExpression("x-x") == "0",
               "Opposing like terms should cancel.") ||
        !check(simplifyExpression("x*y+y*x") == "2*x*y",
               "Commuted product terms should compare as like terms.") ||
        !check(simplifyExpression("x*x") == "x^2",
               "Repeated factors should combine into a power.") ||
        !check(simplifyExpression("x^2*x^3") == "x^5",
               "Powers with the same base should combine.") ||
        !check(simplifyExpression("2*x*3*x") == "6*x^2",
               "Product coefficients and repeated factors should combine.") ||
        !check(simplifyExpression("(x+1)*(x+1)") == "(x+1)^2",
               "Structurally identical compound factors should combine.") ||
        !check(simplifyExpression("x^2-1") == "x^2-1",
               "Negative constants should remain readable in normalized sums.")) {
        return 1;
    }

    auto unaryNode = std::make_unique<Node>(
        NodeType::SIN,
        std::make_unique<Node>(VariableIdentifier::X));
    auto unaryClone = unaryNode->clone();
    if (!check(unaryClone->getType() == NodeType::SIN &&
                   unaryClone->getLeft()->getType() == NodeType::VARIABLE &&
                   unaryClone->getRight() == nullptr,
               "Cloning a unary function node should preserve its shape.")) {
        return 1;
    }

    Simplifier simplifier;
    auto logNode = std::make_unique<Node>(
        NodeType::LOG,
        std::make_unique<Node>(0.5));
    auto simplifiedLog = simplifier.simplify(logNode.get());
    if (!check(simplifiedLog->getType() == NodeType::CONSTANT &&
                   std::abs(simplifiedLog->getValue() - std::log(0.5)) < 1e-12,
               "The logarithm of a positive value below one should simplify.")) {
        return 1;
    }

    auto zeroPowerNode = std::make_unique<Node>(
        NodeType::POWER,
        std::make_unique<Node>(0.0),
        std::make_unique<Node>(VariableIdentifier::X));
    auto simplifiedZeroPower = simplifier.simplify(zeroPowerNode.get());
    if (!check(simplifiedZeroPower->getType() == NodeType::POWER,
               "A zero base with a variable exponent should not simplify to zero.")) {
        return 1;
    }

    auto zeroOverVariable = std::make_unique<Node>(
        NodeType::DIVIDE,
        std::make_unique<Node>(0.0),
        std::make_unique<Node>(VariableIdentifier::X));
    auto simplifiedZeroOverVariable = simplifier.simplify(zeroOverVariable.get());
    if (!check(simplifiedZeroOverVariable->getType() == NodeType::DIVIDE,
               "Simplifying 0/x should preserve the denominator's domain restriction.")) {
        return 1;
    }

    auto nearZeroSum = std::make_unique<Node>(
        NodeType::ADD,
        std::make_unique<Node>(1e-10),
        std::make_unique<Node>(VariableIdentifier::X));
    auto simplifiedNearZeroSum = simplifier.simplify(nearZeroSum.get());
    if (!check(simplifiedNearZeroSum->getType() == NodeType::ADD,
               "A non-zero constant must not be treated as an algebraic identity.")) {
        return 1;
    }

    bool rejectedZeroToZero = false;
    auto zeroToZero = std::make_unique<Node>(
        NodeType::POWER,
        std::make_unique<Node>(0.0),
        std::make_unique<Node>(0.0));
    try {
        simplifier.simplify(zeroToZero.get());
    } catch (const std::runtime_error&) {
        rejectedZeroToZero = true;
    }
    if (!check(rejectedZeroToZero, "The undefined power 0^0 should be rejected.")) {
        return 1;
    }

    Parser productParser("x*y");
    auto product = productParser.getAST();
    Differentiator differentiator;
    auto productDerivative = differentiator.differentiate(
        product.get(),
        VariableIdentifier::X);
    if (!check(productDerivative->getType() == NodeType::VARIABLE &&
                   productDerivative->getVariable() == VariableIdentifier::Y,
               "Differentiating x*y with respect to x should prune the zero product term.")) {
        return 1;
    }

    if (!check(Expression("y^z").getDiff('x') == "0",
               "An expression independent of x should differentiate to zero.") ||
        !check(Expression("x*x").getDiff('x') == "2*x",
               "The final derivative should combine like product-rule terms.") ||
        !check(Expression("(x+1)*(x+1)").getDiff('x') == "2*x+2",
               "The final derivative should collect terms from repeated compound factors.") ||
        !check(Expression("sin(x)^y").getDiff('x') ==
                   "y*sin(x)^(y-1)*cos(x)",
               "A unary base should clone and differentiate correctly.") ||
        !check(Expression("x^(y+1)").getDiff('x') == "(y+1)*x^y",
               "A compound exponent independent of x should use and simplify the power rule.")) {
        return 1;
    }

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

    const std::string nativeDerivative = readResult(output, required);
    Expression expressionObject("x^2");
    if (!check(status == MATH_ENGINE_SUCCESS, "Differentiating x^2 should succeed.") ||
        !check(nativeDerivative == "2*x", "Expected the simplified derivative 2*x.") ||
        !check(expressionObject.getDiff('x') == nativeDerivative,
               "The native API and Expression entry points should return the same derivative.")) {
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
