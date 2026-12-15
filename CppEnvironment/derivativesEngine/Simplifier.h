#pragma once
#include <memory>
#include <cmath>
#include <stdexcept>
#include <vector>
#include "FunctionDataStructure.h"

using namespace std;

class Simplifier {
public:
    Simplifier() = default;

    unique_ptr<Node> simplify(const Node* root) {
        if (!root) return nullptr;

        if (root->getType() == NodeType::CONSTANT) {return make_unique<Node>(root->getValue());}
        if (root->getType() == NodeType::VARIABLE) {return make_unique<Node>(root->getVariable());}

        /// Step 1: Call recursively left subtree and right subtree (Bottom-Up Post-Order Traversal)
        auto simplifiedLeft = simplify(root->getLeft());
        auto simplifiedRight = simplify(root->getRight());

        /// Step 2: Identify cases of every node of each subtree (unary case)
        if (simplifiedLeft && !simplifiedRight) {
            if (simplifiedLeft->getType() == NodeType::CONSTANT) {
                auto value = simplifiedLeft->getValue();

                switch (root->getType()) {
                    case NodeType::SIN: return make_unique <Node>(sin(value));
                    case NodeType::COS: return make_unique <Node>(cos(value));
                    case NodeType::EXP: return make_unique <Node>(exp(value));
                    case NodeType::LOG:
                        if (value <= 0) throw runtime_error("Domain error: Logarithm value must be positive");
                        return make_unique <Node>(log(value));
                    default: break;
                }
            }
            return make_unique <Node>(root->getType(), std::move(simplifiedLeft));
        }

        /// Step 3: Binary operators
        /// If both sides are constant these should immediately be simplified.
        if (simplifiedLeft->getType() == NodeType::CONSTANT
        && simplifiedRight->getType() == NodeType::CONSTANT) {
            const auto ltValue = simplifiedLeft->getValue();
            const auto rtValue = simplifiedRight->getValue();

            switch (root->getType()) {
                case NodeType::ADD: return make_unique <Node>(ltValue + rtValue);
                case NodeType::SUBTRACT: return make_unique <Node>(ltValue - rtValue);
                case NodeType::MULTIPLY: return make_unique <Node>(ltValue * rtValue);
                case NodeType::DIVIDE:
                    if ( rtValue == 0.0 ) throw runtime_error("Domain error: Division by zero cannot be performed");
                    return make_unique <Node>(ltValue / rtValue);
                case NodeType::POWER:
                    if (ltValue == 0.0 && rtValue <= 0.0) {
                        throw runtime_error("Domain error: Zero cannot be raised to a non-positive power");
                    }
                    if (ltValue < 0.0 && std::floor(rtValue) != rtValue) {
                        throw runtime_error("Domain error: A negative base requires an integer exponent");
                    }
                    return make_unique<Node>(pow(ltValue, rtValue));
                default: break;
            }
        }

        /// Step 4: Algebric Redundancy Eliminations
        /// Inspect identities and annihilators side-by-side
        NodeType op = root->getType();

        if (op == NodeType::ADD || op == NodeType::SUBTRACT) {
            return normalizeAdditive(
                op,
                simplifiedLeft.get(),
                simplifiedRight.get());
        }

        if (op == NodeType::MULTIPLY) {
            return normalizeProduct(
                simplifiedLeft.get(),
                simplifiedRight.get());
        }

        switch (op) {
            case NodeType::DIVIDE:
                if (isConstant(simplifiedRight.get(),1.0)) return simplifiedLeft;

                break;
            case NodeType::POWER:
                if (isConstant(simplifiedRight.get(),1.0)) return simplifiedLeft;
                if (isConstant(simplifiedRight.get(),0.0)) return make_unique<Node>(1.0);
                if (isConstant(simplifiedLeft.get(),1.0)) return make_unique<Node>(1.0);

                break;
            default: break;
        }

        // If no simplification rules were found, make a new unique node with the simplified subtrees
        return make_unique<Node>(op, std::move(simplifiedLeft), std::move(simplifiedRight));
    }
private:
    struct AdditiveTerm {
        double coefficient;
        unique_ptr<Node> base;
    };

    struct MultiplicativeFactor {
        double exponent;
        unique_ptr<Node> base;
    };

    static bool structurallyEqual(const Node* left, const Node* right) {
        if (left == right) return true;
        if (!left || !right || left->getType() != right->getType()) return false;

        switch (left->getType()) {
            case NodeType::CONSTANT:
                return left->getValue() == right->getValue();
            case NodeType::VARIABLE:
                return left->getVariable() == right->getVariable();
            case NodeType::ADD:
            case NodeType::MULTIPLY:
                return (structurallyEqual(left->getLeft(), right->getLeft()) &&
                        structurallyEqual(left->getRight(), right->getRight())) ||
                       (structurallyEqual(left->getLeft(), right->getRight()) &&
                        structurallyEqual(left->getRight(), right->getLeft()));
            default:
                return structurallyEqual(left->getLeft(), right->getLeft()) &&
                       structurallyEqual(left->getRight(), right->getRight());
        }
    }

    static void collectAdditiveTerms(
        const Node* node,
        double sign,
        double& constant,
        vector<AdditiveTerm>& terms)
    {
        if (node->getType() == NodeType::ADD) {
            collectAdditiveTerms(node->getLeft(), sign, constant, terms);
            collectAdditiveTerms(node->getRight(), sign, constant, terms);
            return;
        }
        if (node->getType() == NodeType::SUBTRACT) {
            collectAdditiveTerms(node->getLeft(), sign, constant, terms);
            collectAdditiveTerms(node->getRight(), -sign, constant, terms);
            return;
        }

        double coefficient = sign;
        const Node* base = node;
        if (node->getType() == NodeType::CONSTANT) {
            constant += coefficient * node->getValue();
            return;
        }
        if (node->getType() == NodeType::MULTIPLY) {
            if (node->getLeft()->getType() == NodeType::CONSTANT) {
                coefficient *= node->getLeft()->getValue();
                base = node->getRight();
            } else if (node->getRight()->getType() == NodeType::CONSTANT) {
                coefficient *= node->getRight()->getValue();
                base = node->getLeft();
            }
        }

        if (coefficient == 0.0) return;
        for (auto& term : terms) {
            if (structurallyEqual(term.base.get(), base)) {
                term.coefficient += coefficient;
                return;
            }
        }
        terms.push_back({coefficient, base->clone()});
    }

    unique_ptr<Node> normalizeAdditive(
        NodeType op,
        const Node* left,
        const Node* right)
    {
        double constant = 0.0;
        vector<AdditiveTerm> terms;
        collectAdditiveTerms(left, 1.0, constant, terms);
        collectAdditiveTerms(
            right,
            op == NodeType::SUBTRACT ? -1.0 : 1.0,
            constant,
            terms);

        unique_ptr<Node> result;
        auto append = [&](double signedCoefficient, unique_ptr<Node> base) {
            const double magnitude = std::abs(signedCoefficient);
            unique_ptr<Node> term = magnitude == 1.0
                ? std::move(base)
                : make_unique<Node>(
                    NodeType::MULTIPLY,
                    make_unique<Node>(magnitude),
                    std::move(base));

            if (!result) {
                result = signedCoefficient < 0.0
                    ? make_unique<Node>(
                        NodeType::SUBTRACT,
                        make_unique<Node>(0.0),
                        std::move(term))
                    : std::move(term);
            } else if (signedCoefficient < 0.0) {
                result = make_unique<Node>(
                    NodeType::SUBTRACT,
                    std::move(result),
                    std::move(term));
            } else {
                result = make_unique<Node>(
                    NodeType::ADD,
                    std::move(result),
                    std::move(term));
            }
        };

        for (auto& term : terms) {
            if (term.coefficient == 0.0) continue;
            append(term.coefficient, std::move(term.base));
        }
        if (constant != 0.0 || !result) {
            if (!result) {
                result = make_unique<Node>(constant);
            } else if (constant < 0.0) {
                result = make_unique<Node>(
                    NodeType::SUBTRACT,
                    std::move(result),
                    make_unique<Node>(std::abs(constant)));
            } else {
                result = make_unique<Node>(
                    NodeType::ADD,
                    std::move(result),
                    make_unique<Node>(constant));
            }
        }
        return result;
    }

    static void collectFactors(
        const Node* node,
        double& coefficient,
        vector<MultiplicativeFactor>& factors)
    {
        if (node->getType() == NodeType::MULTIPLY) {
            collectFactors(node->getLeft(), coefficient, factors);
            collectFactors(node->getRight(), coefficient, factors);
            return;
        }
        if (node->getType() == NodeType::CONSTANT) {
            coefficient *= node->getValue();
            return;
        }

        const Node* base = node;
        double exponent = 1.0;
        if (node->getType() == NodeType::POWER &&
            node->getRight()->getType() == NodeType::CONSTANT) {
            base = node->getLeft();
            exponent = node->getRight()->getValue();
        }

        for (auto& factor : factors) {
            if (structurallyEqual(factor.base.get(), base)) {
                factor.exponent += exponent;
                return;
            }
        }
        factors.push_back({exponent, base->clone()});
    }

    unique_ptr<Node> normalizeProduct(const Node* left, const Node* right) {
        double coefficient = 1.0;
        vector<MultiplicativeFactor> factors;
        collectFactors(left, coefficient, factors);
        collectFactors(right, coefficient, factors);

        if (coefficient == 0.0) return make_unique<Node>(0.0);

        unique_ptr<Node> result;
        auto append = [&](unique_ptr<Node> factor) {
            if (!result) {
                result = std::move(factor);
            } else {
                result = make_unique<Node>(
                    NodeType::MULTIPLY,
                    std::move(result),
                    std::move(factor));
            }
        };

        if (coefficient != 1.0 || factors.empty()) {
            append(make_unique<Node>(coefficient));
        }
        for (auto& factor : factors) {
            if (factor.exponent == 0.0) continue;
            if (factor.exponent == 1.0) {
                append(std::move(factor.base));
            } else {
                append(make_unique<Node>(
                    NodeType::POWER,
                    std::move(factor.base),
                    make_unique<Node>(factor.exponent)));
            }
        }
        return result ? std::move(result) : make_unique<Node>(coefficient);
    }

    // Helper to check if a node is a specific constant value safely
    static bool isConstant(const Node* node, double value) {
        return node && node->getType() == NodeType::CONSTANT && node->getValue() == value;
    }
};