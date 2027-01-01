/* Spa Bluez5 transmit backoff */
/* SPDX-License-Identifier: MIT */

#ifndef SPA_BLUEZ5_TX_BACKOFF_H
#define SPA_BLUEZ5_TX_BACKOFF_H

#include <stdbool.h>
#include <stdint.h>

#include <spa/utils/defs.h>

/*
 * The controller retransmits A2DP packets until the headset acknowledges them.
 * A headset that is busy with another source makes this take up all radio time,
 * and other devices on the same adapter lag. Once a packet is stuck, send single
 * probe packets with growing gaps until they get through quickly again.
 */

/* Shorter stalls are hidden by the headset's buffer */
#define BACKOFF_STALL_NSEC	(100 * SPA_NSEC_PER_MSEC)
#define BACKOFF_FAST_NSEC	(15 * SPA_NSEC_PER_MSEC)
#define BACKOFF_SCORE		3
#define BACKOFF_MAX_SKIP	16

struct spa_bt_backoff {
	bool active;
	bool probing;
	uint32_t score;		/* fast minus slow probes */
	uint32_t gap;		/* packets to skip after a slow probe */
	uint32_t skip;		/* packets left to skip */
	uint64_t usual;		/* typical latency, rises slowly so that stalls hardly count */
};

/**
 * Decide whether to send or drop the next packet.
 *
 * \param queue number of unacknowledged packets
 * \param age time since the oldest of them was sent
 * \param latency latency of the last acknowledged packet
 * \param interval time between packets
 * \return true to send the packet
 */
static inline bool spa_bt_backoff_send(struct spa_bt_backoff *b, uint32_t queue,
		uint64_t age, uint64_t latency, uint64_t interval)
{
	if (!b->active) {
		if (queue == 0 || age < BACKOFF_STALL_NSEC) {
			if (latency < b->usual)
				b->usual -= (b->usual - latency) / 16;
			else
				b->usual += (latency - b->usual) / 256;
			return true;
		}
		b->active = true;
		b->probing = false;
		b->score = 0;
		b->gap = 1;
		b->skip = 0;
	}

	if (queue > 0)
		return false;

	if (b->probing) {
		uint64_t limit = SPA_MAX(interval, (uint64_t)BACKOFF_FAST_NSEC);

		limit = SPA_MAX(limit, b->usual * 3 / 2);
		b->probing = false;

		if (latency > limit) {
			if (b->score > 0)
				b->score--;
			b->skip = b->gap;
			b->gap = SPA_MIN(b->gap * 2, (uint32_t)BACKOFF_MAX_SKIP);
		} else if (++b->score < BACKOFF_SCORE) {
			b->gap = SPA_MAX(b->gap / 2, 1u);
		} else {
			b->active = false;
			return true;
		}
	}

	if (b->skip > 0) {
		b->skip--;
		return false;
	}

	b->probing = true;
	return true;
}

#endif
