/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#include <zephyr/ztest.h>

struct wide {
	uint32_t val[5];
};

/*
 * Run every kind of operation on one integer type. Depending on the target,
 * the compiler expands them inline or calls the library function of that size.
 */
#define TEST_INTEGER(type)                                                                         \
	do {                                                                                       \
		static _Atomic type obj;                                                           \
		type expected = 0x12;                                                              \
                                                                                                   \
		atomic_store(&obj, (type)0x12);                                                    \
		zexpect_equal(atomic_load(&obj), (type)0x12);                                      \
		zexpect_equal(atomic_exchange(&obj, (type)0x34), (type)0x12);                      \
		zexpect_false(atomic_compare_exchange_strong(&obj, &expected, (type)0x56));        \
		zexpect_equal(expected, (type)0x34);                                               \
		zexpect_true(atomic_compare_exchange_strong(&obj, &expected, (type)0x56));         \
		zexpect_equal(atomic_fetch_add(&obj, (type)0x0a), (type)0x56);                     \
		zexpect_equal(atomic_fetch_sub(&obj, (type)0x61), (type)0x60);                     \
		zexpect_equal(atomic_fetch_or(&obj, (type)0x0f), (type)-1);                        \
		zexpect_equal(atomic_fetch_and(&obj, (type)0x3c), (type)-1);                       \
		zexpect_equal(atomic_fetch_xor(&obj, (type)0x0c), (type)0x3c);                     \
		zexpect_equal(++obj, (type)0x31);                                                  \
		zexpect_equal(--obj, (type)0x30);                                                  \
	} while (false)

ZTEST(stdatomic, test_integer)
{
	TEST_INTEGER(uint8_t);
	TEST_INTEGER(uint16_t);
	TEST_INTEGER(uint32_t);
	TEST_INTEGER(uint64_t);
}

ZTEST(stdatomic, test_flag)
{
	static atomic_flag flag = ATOMIC_FLAG_INIT;

	zexpect_false(atomic_flag_test_and_set(&flag));
	zexpect_true(atomic_flag_test_and_set(&flag));
	atomic_flag_clear(&flag);
	zexpect_false(atomic_flag_test_and_set(&flag));
}

ZTEST(stdatomic, test_struct)
{
	static _Atomic struct wide obj;
	struct wide first = {.val = {1, 2, 3, 4, 5}};
	struct wide second = {.val = {6, 7, 8, 9, 10}};
	struct wide tmp;

	atomic_store(&obj, first);
	tmp = atomic_load(&obj);
	zexpect_mem_equal(&tmp, &first, sizeof(tmp));

	tmp = atomic_exchange(&obj, second);
	zexpect_mem_equal(&tmp, &first, sizeof(tmp));

	zexpect_false(atomic_compare_exchange_strong(&obj, &tmp, first));
	zexpect_mem_equal(&tmp, &second, sizeof(tmp));
	zexpect_true(atomic_compare_exchange_strong(&obj, &tmp, first));

	tmp = atomic_load(&obj);
	zexpect_mem_equal(&tmp, &first, sizeof(tmp));
}

ZTEST_SUITE(stdatomic, NULL, NULL, NULL, NULL, NULL);
