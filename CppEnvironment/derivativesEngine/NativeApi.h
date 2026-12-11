#pragma once

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#if defined(MATH_ENGINE_NATIVE_EXPORTS)
#define MATH_ENGINE_API __declspec(dllexport)
#else
#define MATH_ENGINE_API __declspec(dllimport)
#endif
#else
#define MATH_ENGINE_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef enum MathEngineStatus {
    MATH_ENGINE_SUCCESS = 0,
    MATH_ENGINE_BUFFER_TOO_SMALL = 1,
    MATH_ENGINE_INVALID_ARGUMENT = 2,
    MATH_ENGINE_PARSE_ERROR = 3,
    MATH_ENGINE_UNSUPPORTED_OPERATION = 4,
    MATH_ENGINE_INTERNAL_ERROR = 5
} MathEngineStatus;

MATH_ENGINE_API MathEngineStatus math_engine_differentiate(
    const uint8_t* expression_utf8,
    size_t expression_length,
    uint8_t variable,
    uint8_t* result_utf8,
    size_t result_capacity,
    size_t* result_required);

#ifdef __cplusplus
}
#endif
