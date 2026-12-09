/*
 * Performance counters software interface.
 *
 * $Copyright Open Broadcom Corporation$
 *
 * $Id: bcmperf.h 241182 2011-02-17 21:50:03Z $
 */
#ifndef _BCMPERF_H_
#define _BCMPERF_H_
#define BCMPERF_ENABLE_INSTRCOUNT()
#define BCMPERF_ENABLE_ICACHE_MISS()
#define BCMPERF_ENABLE_ICACHE_HIT()
#define	BCMPERF_GETICACHE_MISS(x)	((x) = 0)
#define	BCMPERF_GETICACHE_HIT(x)	((x) = 0)
#define	BCMPERF_GETINSTRCOUNT(x)	((x) = 0)
#endif 
