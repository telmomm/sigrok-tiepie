#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <inttypes.h>
#include <libtiepie-hw.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hs5_marker.h"

static int check_status(const char *operation)
{
	tiepie_hw_status status = tiepie_hw_get_last_status();
	if (status == TIEPIE_HW_STATUS_SUCCESS)
		return 1;
	fprintf(stderr, "%s failed (TiePie status %d)\n", operation, (int)status);
	return 0;
}

int main(int argc, char **argv)
{
	tiepie_hw_handle item = TIEPIE_HW_HANDLE_INVALID;
	tiepie_hw_handle scope = TIEPIE_HW_HANDLE_INVALID;
	tiepie_hw_status status;
	char *end;
	unsigned long parsed;
	double requested = 0, actual;
	int is_set, is_rate, result = EXIT_FAILURE;

	if ((argc != 3 && argc != 4) || argv[1][0] < '0' || argv[1][0] > '9') {
		fprintf(stderr, "Usage: %s SERIAL {get-rate|get-range|set-rate HZ|set-range VOLTS}\n", argv[0]);
		return EXIT_FAILURE;
	}
	is_set = strcmp(argv[2], "set-rate") == 0 || strcmp(argv[2], "set-range") == 0;
	is_rate = strcmp(argv[2], "set-rate") == 0 || strcmp(argv[2], "get-rate") == 0;
	if ((!is_set && strcmp(argv[2], "get-rate") != 0 && strcmp(argv[2], "get-range") != 0) ||
			(is_set ? argc != 4 : argc != 3)) {
		fprintf(stderr, "Invalid operation or number of arguments\n");
		return EXIT_FAILURE;
	}
	errno = 0;
	parsed = strtoul(argv[1], &end, 10);
	if (errno || *end || parsed > UINT32_MAX) {
		fprintf(stderr, "Invalid serial number\n");
		return EXIT_FAILURE;
	}
	if (is_set) {
		errno = 0;
		requested = strtod(argv[3], &end);
		if (errno || end == argv[3] || *end || !isfinite(requested) || requested <= 0) {
			fprintf(stderr, "Requested value must be finite and positive\n");
			return EXIT_FAILURE;
		}
	}
	tiepie_hw_init();
	if (!tiepie_hw_is_initialized()) {
		fprintf(stderr, "Cannot initialize SDK\n");
		return EXIT_FAILURE;
	}
	tiepie_hw_devicelist_update();
	if (!check_status("update device list"))
		goto cleanup;
	item = tiepie_hw_devicelist_get_item_by_serial_number((uint32_t)parsed);
	if (!check_status("find device"))
		goto cleanup;
	if (item == TIEPIE_HW_HANDLE_INVALID) {
		fprintf(stderr, "Device not found\n");
		goto cleanup;
	}
	tiepie_hw_productid product = tiepie_hw_devicelistitem_get_product_id(item);
	if (!check_status("read product ID"))
		goto cleanup;
	if (product != TIEPIE_HW_PRODUCTID_HS5) {
		fprintf(stderr, "Selected device is not an HS5\n");
		goto cleanup;
	}
	scope = tiepie_hw_devicelistitem_open_oscilloscope(item);
	if (!check_status("open oscilloscope"))
		goto cleanup;
	if (scope == TIEPIE_HW_HANDLE_INVALID) {
		fprintf(stderr, "Invalid oscilloscope handle\n");
		goto cleanup;
	}
	if (fprintf(stderr, "Operation: %s%s\n", argv[2], is_rate ? " (Hz)" : " (CH1, V)") < 0)
		goto output_error;
	if (is_set && fprintf(stderr, "Requested: %.17g\n", requested) < 0)
		goto output_error;
	if (!hs5_marker("begin"))
		goto cleanup;
	if (is_rate)
		actual = is_set ? tiepie_hw_oscilloscope_set_sample_rate(scope, requested)
				: tiepie_hw_oscilloscope_get_sample_rate(scope);
	else
		actual = is_set ? tiepie_hw_oscilloscope_channel_set_range(scope, 0, requested)
				: tiepie_hw_oscilloscope_channel_get_range(scope, 0);
	status = tiepie_hw_get_last_status();
	if (!hs5_marker("end"))
		goto cleanup;
	if (fprintf(stderr, "SDK status: %d; returned value: %.17g\n", (int)status, actual) < 0 ||
			fflush(stderr) != 0)
		goto output_error;
	if (status != TIEPIE_HW_STATUS_SUCCESS &&
			!(is_set && (status == TIEPIE_HW_STATUS_VALUE_MODIFIED ||
					status == TIEPIE_HW_STATUS_VALUE_CLIPPED))) {
		fprintf(stderr, "Operation failed\n");
		goto cleanup;
	}
	if (!isfinite(actual) || actual <= 0) {
		fprintf(stderr, "SDK returned an invalid value\n");
		goto cleanup;
	}
	if (status != TIEPIE_HW_STATUS_SUCCESS)
		fprintf(stderr, "WARNING: SDK adjusted the requested value\n");
	result = EXIT_SUCCESS;
	goto cleanup;

output_error:
	perror("write experiment log");
cleanup:
	if (scope != TIEPIE_HW_HANDLE_INVALID) {
		tiepie_hw_object_close(scope);
		if (!check_status("close oscilloscope"))
			result = EXIT_FAILURE;
	}
	if (item != TIEPIE_HW_HANDLE_INVALID) {
		tiepie_hw_object_close(item);
		if (!check_status("close device-list item"))
			result = EXIT_FAILURE;
	}
	tiepie_hw_fini();
	if (fflush(stderr) != 0) {
		perror("flush experiment log");
		result = EXIT_FAILURE;
	}
	return result;
}
