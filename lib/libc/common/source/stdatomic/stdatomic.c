/*
 * SPDX-FileCopyrightText: Copyright The Zephyr Project Contributors
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Lock-based fallback for C11 atomic operations
 *
 * The compiler expands the operations of <stdatomic.h> (and the __atomic
 * builtins behind them) inline when the target has suitable instructions.
 * For all other objects it emits calls to the functions defined here, which
 * a hosted toolchain would take from libatomic.
 *
 * The functions are atomic with respect to threads, interrupt service
 * routines and other CPUs. They are not atomic with respect to interrupts
 * that are not masked by a spinlock, like zero-latency interrupts.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/spinlock.h>
#include <zephyr/toolchain.h>

/*
 * The compiler knows the __atomic functions as builtins, partly with a
 * different signature than the library call it emits. They are therefore
 * defined under a private name and only get the expected symbol name.
 */
#define ATOMIC_SYM(name) __asm__(STRINGIFY(__USER_LABEL_PREFIX__) #name)

static struct k_spinlock lock;

static inline k_spinlock_key_t atomic_lock(void)
{
#ifdef CONFIG_USERSPACE
	/* A user thread can not lock interrupts, the operation would not be atomic. */
	if (k_is_user_context()) {
		k_oops();
	}
#endif /* CONFIG_USERSPACE */

	return k_spin_lock(&lock);
}

static inline void atomic_unlock(k_spinlock_key_t key)
{
	k_spin_unlock(&lock, key);
}

#define ATOMIC_OP(n, type, op, expr)                                                               \
	type z_atomic_fetch_##op##_##n(volatile void *ptr, type val, int order)                    \
		ATOMIC_SYM(__atomic_fetch_##op##_##n);                                             \
	type z_atomic_##op##_fetch_##n(volatile void *ptr, type val, int order)                    \
		ATOMIC_SYM(__atomic_##op##_fetch_##n);                                             \
                                                                                                   \
	__used type z_atomic_fetch_##op##_##n(volatile void *ptr, type val, __unused int order)    \
	{                                                                                          \
		type *target = (type *)ptr;                                                        \
		k_spinlock_key_t key = atomic_lock();                                              \
		type old = *target;                                                                \
                                                                                                   \
		*target = (type)(expr);                                                            \
		atomic_unlock(key);                                                                \
                                                                                                   \
		return old;                                                                        \
	}                                                                                          \
                                                                                                   \
	__used type z_atomic_##op##_fetch_##n(volatile void *ptr, type val, __unused int order)    \
	{                                                                                          \
		type *target = (type *)ptr;                                                        \
		k_spinlock_key_t key = atomic_lock();                                              \
		type old = *target;                                                                \
                                                                                                   \
		old = (type)(expr);                                                                \
		*target = old;                                                                     \
		atomic_unlock(key);                                                                \
                                                                                                   \
		return old;                                                                        \
	}

#define ATOMIC_SIZED(n, type)                                                                      \
	type z_atomic_load_##n(const volatile void *ptr, int order) ATOMIC_SYM(__atomic_load_##n); \
	void z_atomic_store_##n(volatile void *ptr, type val, int order)                           \
		ATOMIC_SYM(__atomic_store_##n);                                                    \
	type z_atomic_exchange_##n(volatile void *ptr, type val, int order)                        \
		ATOMIC_SYM(__atomic_exchange_##n);                                                 \
	bool z_atomic_compare_exchange_##n(volatile void *ptr, void *expected, type desired,       \
					   int success, int failure)                               \
		ATOMIC_SYM(__atomic_compare_exchange_##n);                                         \
                                                                                                   \
	__used type z_atomic_load_##n(const volatile void *ptr, __unused int order)                \
	{                                                                                          \
		const type *target = (const type *)ptr;                                            \
		k_spinlock_key_t key = atomic_lock();                                              \
		type val = *target;                                                                \
                                                                                                   \
		atomic_unlock(key);                                                                \
                                                                                                   \
		return val;                                                                        \
	}                                                                                          \
                                                                                                   \
	__used void z_atomic_store_##n(volatile void *ptr, type val, __unused int order)           \
	{                                                                                          \
		type *target = (type *)ptr;                                                        \
		k_spinlock_key_t key = atomic_lock();                                              \
                                                                                                   \
		*target = val;                                                                     \
		atomic_unlock(key);                                                                \
	}                                                                                          \
                                                                                                   \
	__used type z_atomic_exchange_##n(volatile void *ptr, type val, __unused int order)        \
	{                                                                                          \
		type *target = (type *)ptr;                                                        \
		k_spinlock_key_t key = atomic_lock();                                              \
		type old = *target;                                                                \
                                                                                                   \
		*target = val;                                                                     \
		atomic_unlock(key);                                                                \
                                                                                                   \
		return old;                                                                        \
	}                                                                                          \
                                                                                                   \
	__used bool z_atomic_compare_exchange_##n(volatile void *ptr, void *expected,              \
						  type desired, __unused int success,              \
						  __unused int failure)                            \
	{                                                                                          \
		type *target = (type *)ptr;                                                        \
		type *exp = expected;                                                              \
		k_spinlock_key_t key = atomic_lock();                                              \
		bool equal = *target == *exp;                                                      \
                                                                                                   \
		if (equal) {                                                                       \
			*target = desired;                                                         \
		} else {                                                                           \
			*exp = *target;                                                            \
		}                                                                                  \
		atomic_unlock(key);                                                                \
                                                                                                   \
		return equal;                                                                      \
	}                                                                                          \
                                                                                                   \
	ATOMIC_OP(n, type, add, old + val)                                                         \
	ATOMIC_OP(n, type, sub, old - val)                                                         \
	ATOMIC_OP(n, type, and, old & val)                                                         \
	ATOMIC_OP(n, type, or, old | val)                                                          \
	ATOMIC_OP(n, type, xor, old ^ val)                                                         \
	ATOMIC_OP(n, type, nand, ~(old & val))

ATOMIC_SIZED(1, uint8_t)
ATOMIC_SIZED(2, uint16_t)
ATOMIC_SIZED(4, uint32_t)
ATOMIC_SIZED(8, uint64_t)
#ifdef __SIZEOF_INT128__
ATOMIC_SIZED(16, __uint128_t)
#endif /* __SIZEOF_INT128__ */

void z_atomic_load(size_t size, const void *ptr, void *ret, int order) ATOMIC_SYM(__atomic_load);
void z_atomic_store(size_t size, void *ptr, const void *val, int order) ATOMIC_SYM(__atomic_store);
void z_atomic_exchange(size_t size, void *ptr, const void *val, void *ret, int order)
	ATOMIC_SYM(__atomic_exchange);
bool z_atomic_compare_exchange(size_t size, void *ptr, void *expected, const void *desired,
			       int success, int failure) ATOMIC_SYM(__atomic_compare_exchange);
bool z_atomic_test_and_set(volatile void *ptr, int order) ATOMIC_SYM(__atomic_test_and_set);
bool z_atomic_is_lock_free(size_t size, const volatile void *ptr)
	ATOMIC_SYM(__atomic_is_lock_free);

__used void z_atomic_load(size_t size, const void *ptr, void *ret, __unused int order)
{
	k_spinlock_key_t key = atomic_lock();

	memcpy(ret, ptr, size);
	atomic_unlock(key);
}

__used void z_atomic_store(size_t size, void *ptr, const void *val, __unused int order)
{
	k_spinlock_key_t key = atomic_lock();

	memcpy(ptr, val, size);
	atomic_unlock(key);
}

__used void z_atomic_exchange(size_t size, void *ptr, const void *val, void *ret,
			      __unused int order)
{
	k_spinlock_key_t key = atomic_lock();

	memcpy(ret, ptr, size);
	memcpy(ptr, val, size);
	atomic_unlock(key);
}

__used bool z_atomic_compare_exchange(size_t size, void *ptr, void *expected, const void *desired,
				      __unused int success, __unused int failure)
{
	k_spinlock_key_t key = atomic_lock();
	bool equal = memcmp(ptr, expected, size) == 0;

	if (equal) {
		memcpy(ptr, desired, size);
	} else {
		memcpy(expected, ptr, size);
	}
	atomic_unlock(key);

	return equal;
}

__used bool z_atomic_test_and_set(volatile void *ptr, __unused int order)
{
	uint8_t *target = (uint8_t *)ptr;
	k_spinlock_key_t key = atomic_lock();
	bool old = *target != 0U;

	*target = 1U;
	atomic_unlock(key);

	return old;
}

/* Only asked for objects the compiler does not handle inline, which all take the lock. */
__used bool z_atomic_is_lock_free(__unused size_t size, __unused const volatile void *ptr)
{
	return false;
}
