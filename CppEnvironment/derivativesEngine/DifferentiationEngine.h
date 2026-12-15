#pragma once
#include <memory>
#include <cctype>
#include <unordered_map>
#include "FunctionDataStructure.h"

using namespace std;

class Differentiator {
public:
    Differentiator() = default;

    unique_ptr<Node> differentiate(const Node* root, VariableIdentifier dx) {
        dependencyCache.clear();
        return differentiateNode(root, dx);
    }

private:
    unordered_map<const Node*, bool> dependencyCache;

    bool dependsOn(const Node* node, VariableIdentifier dx) {
        if (!node) return false;

        const auto cached = dependencyCache.find(node);
        if (cached != dependencyCache.end()) return cached->second;

        bool result = false;
        switch (node->getType()) {
            case NodeType::CONSTANT:
                result = false;
                break;
            case NodeType::VARIABLE:
                result = node->getVariable() == dx;
                break;
            default:
                result = dependsOn(node->getLeft(), dx) || dependsOn(node->getRight(), dx);
                break;
        }

        dependencyCache.emplace(node, result);
        return result;
    }

    unique_ptr<Node> differentiateNode(const Node* root, VariableIdentifier dx) {
        if (!root) return nullptr;
        if (!dependsOn(root, dx)) return createConstantNode(0.0);

        switch (root->getType()) {
            case NodeType::CONSTANT:
                return createConstantNode(0.0);
            case NodeType::VARIABLE:
                if (root->getVariable() == dx) {
                    return createConstantNode(1.0);
                }
                return createConstantNode(0.0);
            case NodeType::ADD:
                return createAddNode(
                    differentiateNode(root->getLeft(), dx),
                    differentiateNode(root->getRight(), dx)
                    );
            case NodeType::SUBTRACT:
                return createSubtractNode(
                    differentiateNode(root->getLeft(), dx),
                    differentiateNode(root->getRight(), dx)
                    );
            case NodeType::MULTIPLY: {
                const Node* left = root->getLeft();
                const Node* right = root->getRight();
                const bool leftDepends = dependsOn(left, dx);
                const bool rightDepends = dependsOn(right, dx);

                if (!leftDepends) {
                    return createMultiplyNode(
                        left->clone(),
                        differentiateNode(right, dx));
                }
                if (!rightDepends) {
                    return createMultiplyNode(
                        differentiateNode(left, dx),
                        right->clone());
                }

                return createAddNode(
                    createMultiplyNode(differentiateNode(left, dx), right->clone()),
                    createMultiplyNode(left->clone(), differentiateNode(right, dx)));
            }
            case NodeType::DIVIDE: {
                const Node* numerator = root->getLeft();
                const Node* denominator = root->getRight();
                const bool numeratorDepends = dependsOn(numerator, dx);
                const bool denominatorDepends = dependsOn(denominator, dx);
                auto denominatorSquared = createBinaryNode(
                    NodeType::POWER, denominator->clone(), createConstantNode(2.0));

                if (!numeratorDepends) {
                    auto derivativeNumerator = createSubtractNode(
                        createConstantNode(0.0),
                        createMultiplyNode(
                            numerator->clone(),
                            differentiateNode(denominator, dx)));
                    return createDivideNode(
                        std::move(derivativeNumerator),
                        std::move(denominatorSquared));
                }
                if (!denominatorDepends) {
                    return createDivideNode(
                        createMultiplyNode(
                            differentiateNode(numerator, dx),
                            denominator->clone()),
                        std::move(denominatorSquared));
                }

                return createDivideNode(
                    createSubtractNode(
                        createMultiplyNode(
                            differentiateNode(numerator, dx),
                            denominator->clone()),
                        createMultiplyNode(
                            numerator->clone(),
                            differentiateNode(denominator, dx))),
                    std::move(denominatorSquared));
            }
            case NodeType::SIN: {
                auto uPrime = differentiateNode(root->getLeft(), dx);
                if (isZero(uPrime.get())) return uPrime;
                return createMultiplyNode(
                    createUnaryNode(NodeType::COS, root->getLeft()->clone()),
                    std::move(uPrime));
            }
            case NodeType::COS: {
                auto uPrime = differentiateNode(root->getLeft(), dx);
                if (isZero(uPrime.get())) return uPrime;
                return createSubtractNode(
                    createConstantNode(0.0),
                    createMultiplyNode(
                        createUnaryNode(NodeType::SIN, root->getLeft()->clone()),
                        std::move(uPrime)));
            }
            case NodeType::EXP: { // Rule: (e^u)' = eexpexp^u * u'
                auto uPrime = differentiateNode(root->getLeft(), dx);
                if (isZero(uPrime.get())) return uPrime;
                return createMultiplyNode(
                    createUnaryNode(NodeType::EXP, root->getLeft()->clone()),
                    std::move(uPrime));
            }
            case NodeType::LOG: { // Rule: (ln(u))' = (1 / u) * u'  or simplier u' / u
                auto uPrime = differentiateNode(root->getLeft(), dx);
                if (isZero(uPrime.get())) return uPrime;
                return createDivideNode(
                    std::move(uPrime),
                    root->getLeft()->clone());
            }
            case NodeType::POWER: {
                const bool baseDepends = dependsOn(root->getLeft(), dx);
                const bool exponentDepends = dependsOn(root->getRight(), dx);

                if (!exponentDepends) {
                    auto uPrime = differentiateNode(root->getLeft(), dx);
                    if (isZero(uPrime.get())) return uPrime;
                    auto v_node = root->getRight()->clone();
                    auto exponentMinusOne = createSubtractNode(
                        root->getRight()->clone(),
                        createConstantNode(1.0));
                    auto newPower = createBinaryNode(
                        NodeType::POWER,
                        root->getLeft()->clone(),
                        std::move(exponentMinusOne));
                    return createMultiplyNode(
                        createMultiplyNode(
                            std::move(v_node),
                            std::move(newPower)),
                        std::move(uPrime));
                }

                if (!baseDepends) {
                    auto uPrime = differentiateNode(root->getRight(), dx);
                    if (isZero(uPrime.get())) return uPrime;
                    auto lnBase = createUnaryNode(NodeType::LOG, root->getLeft()->clone());
                    return createMultiplyNode(
                        createMultiplyNode(root->clone(), std::move(lnBase)),
                        std::move(uPrime));
                }

                throw std::runtime_error("Derivatives of a function to the power of another function with respect to their variable are not supported");
            }

            default:
                throw std::runtime_error("Unknown node type!");
        }
    }

    /// Factory methods
    unique_ptr<Node> createConstantNode(double value) {
        return make_unique<Node>(value);
    }

    unique_ptr<Node> createAddNode(unique_ptr<Node> left, unique_ptr<Node> right) {
        if (isZero(left.get())) return right;
        if (isZero(right.get())) return left;
        return createBinaryNode(NodeType::ADD, std::move(left), std::move(right));
    }

    unique_ptr<Node> createSubtractNode(unique_ptr<Node> left, unique_ptr<Node> right) {
        if (isZero(right.get())) return left;
        return createBinaryNode(NodeType::SUBTRACT, std::move(left), std::move(right));
    }

    unique_ptr<Node> createMultiplyNode(unique_ptr<Node> left, unique_ptr<Node> right) {
        if (isZero(left.get()) || isZero(right.get())) return createConstantNode(0.0);
        if (isOne(left.get())) return right;
        if (isOne(right.get())) return left;
        return createBinaryNode(NodeType::MULTIPLY, std::move(left), std::move(right));
    }

    unique_ptr<Node> createDivideNode(unique_ptr<Node> left, unique_ptr<Node> right) {
        if (isZero(left.get())) return createConstantNode(0.0);
        if (isOne(right.get())) return left;
        return createBinaryNode(NodeType::DIVIDE, std::move(left), std::move(right));
    }

    unique_ptr<Node> createBinaryNode(NodeType type, unique_ptr<Node> left, unique_ptr<Node> right) {
        return make_unique<Node>(type, std::move(left), std::move(right));
    }

    unique_ptr<Node> createUnaryNode(NodeType type, unique_ptr<Node> left) {
        return make_unique<Node>(type, std::move(left));
    }

    static bool isZero(const Node* node) {
        return node && node->getType() == NodeType::CONSTANT && node->getValue() == 0.0;
    }

    static bool isOne(const Node* node) {
        return node && node->getType() == NodeType::CONSTANT && node->getValue() == 1.0;
    }
};