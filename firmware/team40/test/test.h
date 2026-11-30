#ifndef TEST_H
#define TEST_H

#include <stdio.h>

extern int failures;

#define CHECK(cond, ...) do { \
    if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

void test_cadence(void);
void test_imu(void);
void test_input(void);
void test_fx(void);
void test_ui(int save);
void test_music(int save);
void test_imu_sim(void);
void runner_sample(float fs, float spm, float *a);

#endif
