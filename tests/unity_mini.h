#ifndef UNITY_MINI_H
#define UNITY_MINI_H

#include <stdio.h>
#include <stdint.h>
#include <string.h>

static int g_unity_tests_run    = 0;
static int g_unity_tests_failed = 0;
static int g_unity_cur_failed   = 0;

#define UNITY_BEGIN() do { \
    g_unity_tests_run = 0; \
    g_unity_tests_failed = 0; \
    printf("========================================\n"); \
    printf("  STM32F411RE Bare-Metal Host Unit Tests\n"); \
    printf("========================================\n"); \
} while (0)

#define RUN_TEST(fn) do { \
    g_unity_cur_failed = 0; \
    g_unity_tests_run++; \
    fn(); \
    if (g_unity_cur_failed) { \
        g_unity_tests_failed++; \
        printf("[FAIL] %s\n", #fn); \
    } else { \
        printf("[PASS] %s\n", #fn); \
    } \
} while (0)

#define UNITY_END() ( \
    printf("----------------------------------------\n"), \
    printf("Total: %d | Passed: %d | Failed: %d\n", \
           g_unity_tests_run, g_unity_tests_run - g_unity_tests_failed, g_unity_tests_failed), \
    printf("========================================\n"), \
    g_unity_tests_failed \
)

#define TEST_ASSERT_TRUE(cond) do { \
    if (!(cond)) { \
        printf("  Assertion failed at %s:%d: expected TRUE (%s)\n", __FILE__, __LINE__, #cond); \
        g_unity_cur_failed = 1; \
        return; \
    } \
} while (0)

#define TEST_ASSERT_FALSE(cond) TEST_ASSERT_TRUE(!(cond))

#define TEST_ASSERT_EQUAL_UINT32(expected, actual) do { \
    uint32_t _e = (uint32_t)(expected); \
    uint32_t _a = (uint32_t)(actual); \
    if (_e != _a) { \
        printf("  Assertion failed at %s:%d: expected 0x%08X (%u), got 0x%08X (%u)\n", \
               __FILE__, __LINE__, _e, _e, _a, _a); \
        g_unity_cur_failed = 1; \
        return; \
    } \
} while (0)

#define TEST_ASSERT_EQUAL_UINT8(expected, actual) \
    TEST_ASSERT_EQUAL_UINT32((uint8_t)(expected), (uint8_t)(actual))

#define TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, actual, len) do { \
    if (memcmp((expected), (actual), (len)) != 0) { \
        printf("  Assertion failed at %s:%d: byte arrays differ\n", __FILE__, __LINE__); \
        g_unity_cur_failed = 1; \
        return; \
    } \
} while (0)

#endif /* UNITY_MINI_H */
