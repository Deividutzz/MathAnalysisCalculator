#pragma once
#include <memory>
#include <string>
#include <cctype>
#include <iostream>

#include "FunctionParser.h"
#include "FunctionUnparser.h"
#include "DifferentiationEngine.h"
#include "FunctionDataStructure.h"
#include "Simplifier.h"
using namespace std;

class Expression {
public:
    Expression(string equation) : parser(equation), expression(parser.getAST()) {
        if (!expression) {
            throw runtime_error("Expression could not be parsed.");
        }
    }

    string getDiff(char dx) {
        if (!expression) {
            return "Error: No valid expression tree found.";
        }

        const VariableIdentifier var = parser.getConverter(dx);
        return getDiff(var);
    }

    string getDiff(VariableIdentifier dx) {
        if (!expression) {
            return "Error: No valid expression tree found.";
        }

        unique_ptr<Node> differential = differentiate(dx);
        Simplifier simplifier;
        differential = simplifier.simplify(differential.get());

        return ASTPrinter::unparse(differential.get());
    }

private:
    Parser parser;
    unique_ptr<Node> expression;

    unique_ptr<Node> differentiate(VariableIdentifier dx) {
        Differentiator diff;

        return diff.differentiate(expression.get(),dx);
    }
};