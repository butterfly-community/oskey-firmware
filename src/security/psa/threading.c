/*
 * Copyright (c) 2026 The Zephyr Project
 * SPDX-License-Identifier: Apache-2.0
 */

#include <mbedtls/threading.h>
#include <zephyr/init.h>

#if defined(OSKEY_PSA_CONFIG_H_) && defined(MBEDTLS_THREADING_ALT)
static void mutex_destroy(mbedtls_platform_mutex_t *mutex)
{
	(void)mutex;
}

static int mutex_lock(mbedtls_platform_mutex_t *mutex)
{
	return k_mutex_lock(mutex, K_FOREVER);
}

static void cond_destroy(mbedtls_platform_condition_variable_t *cond)
{
	(void)cond;
}

static int cond_wait(mbedtls_platform_condition_variable_t *cond, mbedtls_platform_mutex_t *mutex)
{
	return k_condvar_wait(cond, mutex, K_FOREVER);
}

static int threading_init(void)
{
	mbedtls_threading_set_alt(k_mutex_init, mutex_destroy, mutex_lock, k_mutex_unlock,
				  k_condvar_init, cond_destroy, k_condvar_signal,
				  k_condvar_broadcast, cond_wait);
	return 0;
}

/* Register the threading backend before Zephyr initializes Mbed TLS and PSA. */
SYS_INIT(threading_init, POST_KERNEL, 0);
#endif
