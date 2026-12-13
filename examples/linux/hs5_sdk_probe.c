#include <inttypes.h>
#include <libtiepie-hw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int check_status(const char *operation)
{
	tiepie_hw_status status = tiepie_hw_get_last_status();

	if (status == TIEPIE_HW_STATUS_SUCCESS)
		return 1;

	fprintf(stderr, "%s failed (TiePie status %d)\n", operation, (int)status);
	return 0;
}

static int inspect_device(tiepie_hw_handle item, int list_only)
{
	tiepie_hw_handle oscilloscope = TIEPIE_HW_HANDLE_INVALID;
	char *name = NULL;
	uint32_t name_length, buffer_length, copied_length, measure_modes, serial;
	tiepie_hw_productid product_id;
	uint16_t channel_count;
	int result = EXIT_FAILURE;

	name_length = tiepie_hw_devicelistitem_get_name(item, NULL, 0);
	if (!check_status("read device name length"))
		goto cleanup;
	if (name_length == UINT32_MAX) {
		fprintf(stderr, "Device name is too long\n");
		goto cleanup;
	}

	buffer_length = name_length + 1;
	name = malloc(buffer_length);
	if (!name) {
		fprintf(stderr, "Cannot allocate memory for device name\n");
		goto cleanup;
	}

	copied_length = tiepie_hw_devicelistitem_get_name(item, name, buffer_length);
	if (!check_status("read device name"))
		goto cleanup;
	if (copied_length > name_length) {
		fprintf(stderr, "Device name changed while being read\n");
		goto cleanup;
	}
	name[copied_length] = '\0';

	printf("Device: %s\n", name);
	serial = tiepie_hw_devicelistitem_get_serial_number(item);
	if (!check_status("read device serial number"))
		goto cleanup;
	printf("  Serial number: %" PRIu32 "\n", serial);
	product_id = tiepie_hw_devicelistitem_get_product_id(item);
	if (!check_status("read device product ID"))
		goto cleanup;
	printf("  Product ID: %" PRIu32 "\n", (uint32_t)product_id);
	if (list_only) {
		result = EXIT_SUCCESS;
		goto cleanup;
	}
	if (!tiepie_hw_devicelistitem_can_open(
			item, TIEPIE_HW_DEVICETYPE_OSCILLOSCOPE)) {
		if (!check_status("check oscilloscope availability"))
			goto cleanup;
		printf("  Oscilloscope function unavailable\n");
		result = EXIT_SUCCESS;
		goto cleanup;
	}
	if (!check_status("check oscilloscope availability"))
		goto cleanup;

	oscilloscope = tiepie_hw_devicelistitem_open_oscilloscope(item);
	if (!check_status("open oscilloscope"))
		goto cleanup;
	if (oscilloscope == TIEPIE_HW_HANDLE_INVALID) {
		fprintf(stderr, "Opening the oscilloscope returned an invalid handle\n");
		goto cleanup;
	}

	channel_count = tiepie_hw_oscilloscope_get_channel_count(oscilloscope);
	if (!check_status("read oscilloscope channel count"))
		goto cleanup;

	measure_modes = tiepie_hw_oscilloscope_get_measure_modes(oscilloscope);
	if (!check_status("read supported measurement modes"))
		goto cleanup;

	printf("  Analog channels: %" PRIu16 "\n", channel_count);
	printf("  Measurement modes: 0x%08" PRIx32, measure_modes);
	if (measure_modes & TIEPIE_HW_MM_BLOCK)
		printf(" block");
	if (measure_modes & TIEPIE_HW_MM_STREAM)
		printf(" stream");
	putchar('\n');
	result = EXIT_SUCCESS;

cleanup:
	if (oscilloscope != TIEPIE_HW_HANDLE_INVALID) {
		tiepie_hw_object_close(oscilloscope);
		if (!check_status("close oscilloscope"))
			result = EXIT_FAILURE;
	}
	free(name);
	tiepie_hw_object_close(item);
	if (!check_status("close device-list item"))
		result = EXIT_FAILURE;

	return result;
}

int main(int argc, char **argv)
{
	const tiepie_hw_version *version;
	uint32_t device_count;
	int result = EXIT_FAILURE, list_only = 0;

	if (argc == 2 && strcmp(argv[1], "--list-only") == 0)
		list_only = 1;
	else if (argc != 1) {
		fprintf(stderr, "Usage: %s [--list-only]\n", argv[0]);
		return EXIT_FAILURE;
	}

	tiepie_hw_init();
	if (!tiepie_hw_is_initialized()) {
		fprintf(stderr, "Cannot initialize libtiepie-hw\n");
		return EXIT_FAILURE;
	}

	version = tiepie_hw_get_version();
	if (!check_status("read SDK version"))
		goto cleanup;
	if (!version || !version->extra) {
		fprintf(stderr, "SDK returned invalid version information\n");
		goto cleanup;
	}
	printf("SDK: libtiepie-hw %u.%u.%u%s\n", version->major, version->minor,
		version->patch, version->extra);

	tiepie_hw_devicelist_update();
	if (!check_status("update device list"))
		goto cleanup;

	device_count = tiepie_hw_devicelist_get_count();
	if (!check_status("read device count"))
		goto cleanup;
	if (device_count == 0) {
		fprintf(stderr, "No TiePie devices found\n");
		goto cleanup;
	}

	result = EXIT_SUCCESS;
	for (uint32_t index = 0; index < device_count; index++) {
		tiepie_hw_handle item =
			tiepie_hw_devicelist_get_item_by_index(index);

		if (!check_status("get device-list item")) {
			result = EXIT_FAILURE;
			break;
		}
		if (item == TIEPIE_HW_HANDLE_INVALID) {
			fprintf(stderr, "Device-list item %u is invalid\n", index);
			result = EXIT_FAILURE;
			break;
		}
		if (inspect_device(item, list_only) != EXIT_SUCCESS)
			result = EXIT_FAILURE;
	}

cleanup:
	tiepie_hw_fini();

	return result;
}
