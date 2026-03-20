/*
 * test_main.c - Test runner for all vdboot unit tests
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <stdio.h>
#include "test_framework.h"

extern void test_mem_run(void);
extern void test_string_run(void);
extern void test_byteorder_run(void);
extern void test_config_run(void);
extern void test_error_run(void);

int main(void)
{
    printf("\n");
    printf("╔══════════════════════════════════════════╗\n");
    printf("║     vdboot Unit Test Suite v0.1.0        ║\n");
    printf("╚══════════════════════════════════════════╝\n");

    test_error_run();
    test_mem_run();
    test_string_run();
    test_byteorder_run();
    test_config_run();

    printf("\n");
    int failed = test_get_fail_count();
    if (failed > 0) {
        printf("\033[1;31m✗ %d test(s) FAILED\033[0m\n\n", failed);
        return 1;
    }

    printf("\033[1;32m✓ All tests passed!\033[0m\n\n");
    return 0;
}
