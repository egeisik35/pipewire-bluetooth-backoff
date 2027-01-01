/* SPDX-License-Identifier: MIT */

#include <spa/utils/defs.h>

#include "tx-backoff.h"

#define MSEC(x)		((uint64_t)(x) * SPA_NSEC_PER_MSEC)
#define INTERVAL	MSEC(21)

/* Offer packets to a link with the given latency, return how many were sent */
static unsigned int run(struct spa_bt_backoff *b, unsigned int packets, uint64_t latency)
{
	unsigned int i, sent = 0;
	uint64_t age = 0;
	bool queued = false;

	for (i = 0; i < packets; i++) {
		if (queued && age >= latency)
			queued = false;
		if (spa_bt_backoff_send(b, queued ? 1 : 0, age, latency, INTERVAL)) {
			sent++;
			if (!queued)
				age = 0;
			queued = true;
		}
		age += INTERVAL;
	}
	return sent;
}

static void stall(struct spa_bt_backoff *b)
{
	spa_assert_se(!spa_bt_backoff_send(b, 4, MSEC(100), MSEC(7), INTERVAL));
	spa_assert_se(b->active);
}

static void test_healthy(void)
{
	struct spa_bt_backoff b = { 0 };

	spa_assert_se(run(&b, 1000, MSEC(7)) == 1000);
	spa_assert_se(spa_bt_backoff_send(&b, 3, MSEC(99), MSEC(7), INTERVAL));
	spa_assert_se(!b.active);
}

static void test_congested(void)
{
	struct spa_bt_backoff b = { 0 };

	run(&b, 1000, MSEC(7));
	stall(&b);
	run(&b, 100, MSEC(44));
	spa_assert_se(run(&b, 1000, MSEC(44)) < 100);
	spa_assert_se(b.active);
}

static void test_recovery(void)
{
	struct spa_bt_backoff b = { 0 };

	run(&b, 1000, MSEC(7));
	stall(&b);
	run(&b, 1000, MSEC(44));
	run(&b, 50, MSEC(7));
	spa_assert_se(!b.active);
}

static void test_slow_headset(void)
{
	struct spa_bt_backoff b = { 0 };

	/* Always slower than the packet interval, but keeps up with the stream */
	run(&b, 2000, MSEC(28));
	stall(&b);
	run(&b, 100, MSEC(28));
	spa_assert_se(!b.active);
}

static void test_lost_completion(void)
{
	struct spa_bt_backoff b = { 0 };

	stall(&b);
	spa_assert_se(!spa_bt_backoff_send(&b, 1, MSEC(900), MSEC(7), INTERVAL));
	run(&b, 50, MSEC(7));
	spa_assert_se(!b.active);
}

int main(void)
{
	test_healthy();
	test_congested();
	test_recovery();
	test_slow_headset();
	test_lost_completion();
	return 0;
}
