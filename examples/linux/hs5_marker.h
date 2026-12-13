#ifndef HS5_MARKER_H
#define HS5_MARKER_H

#include <inttypes.h>
#include <stdio.h>
#include <time.h>

static int hs5_marker(const char *boundary)
{
	struct timespec now;
	if (clock_gettime(CLOCK_REALTIME, &now) != 0) {
		perror("clock_gettime");
		return 0;
	}
	if (fprintf(stderr, "MARKER %s %jd.%09ld\n",
			boundary, (intmax_t)now.tv_sec, now.tv_nsec) < 0 ||
			fflush(stderr) != 0) {
		perror("write marker");
		return 0;
	}
	return 1;
}

#endif
