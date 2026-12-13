#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <inttypes.h>
#include <libusb.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define TIEPIE_VENDOR_ID 0x0e36
#define TIEPIE_PRODUCT_ID 0x001b
#define HS5_INTERFACE 0
#define HS5_FIRMWARE_ENDPOINTS 6
#define DEFAULT_TIMEOUT_MS 5000

/* flags: the SDK submitted this record only after the 0x88 event arrived. */
#define RECORD_WAIT_FOR_EVENT 0x01
/* flags: bulk/interrupt record; index holds the SDK's idle time in ms. */
#define RECORD_PRE_DELAY 0x02

struct replay_record {
	uint8_t kind;
	uint8_t endpoint;
	uint8_t request;
	uint8_t flags;
	uint16_t value;
	uint16_t index;
	uint32_t payload_length;
	uint32_t expected_length;
};

struct replay_file {
	FILE *file;
	uint32_t remaining;
};

struct async_read {
	struct libusb_transfer *transfer;
	unsigned char *buffer;
	unsigned char *expected;
	uint32_t expected_length;
	int completed;
	int ok;
};

static struct async_read background_read;
static FILE *data_dump; /* optional: raw 0x86 acquisition packets */

static int read_exact(FILE *file, void *buffer, size_t length)
{
	return length == 0 || fread(buffer, length, 1, file) == 1;
}

static int open_replay(const char *path, struct replay_file *replay)
{
	char magic[4];
	uint32_t version, count;

	replay->file = fopen(path, "rb");
	if (!replay->file) {
		perror("open replay");
		return 0;
	}
	if (!read_exact(replay->file, magic, sizeof(magic)) ||
			memcmp(magic, "HS5R", sizeof(magic)) != 0 ||
			!read_exact(replay->file, &version, sizeof(version)) ||
			!read_exact(replay->file, &count, sizeof(count)) ||
			version != 1 || count == 0) {
		fprintf(stderr, "Invalid or unsupported replay file\n");
		fclose(replay->file);
		replay->file = NULL;
		return 0;
	}
	replay->remaining = count;
	return 1;
}

/* Firmware descriptor: one alternate 0 with the six bulk endpoints. */
static int firmware_running(libusb_device *device)
{
	struct libusb_config_descriptor *config;
	int running = 0;

	if (libusb_get_active_config_descriptor(device, &config) != LIBUSB_SUCCESS)
		return 0;
	if (config->bNumInterfaces >= 1) {
		const struct libusb_interface *interface = &config->interface[0];

		running = interface->num_altsetting == 1 &&
			interface->altsetting[0].bNumEndpoints == HS5_FIRMWARE_ENDPOINTS;
	}
	libusb_free_config_descriptor(config);
	return running;
}

static void release_handle(libusb_device_handle *handle)
{
	if (!handle)
		return;
	libusb_release_interface(handle, HS5_INTERFACE);
	libusb_close(handle);
}

static int validate_command_reply(const unsigned char *actual, int actual_length,
		const unsigned char *expected, uint32_t expected_length, uint8_t endpoint)
{
	(void)actual;
	(void)expected;
	(void)endpoint;
	return actual_length == (int)expected_length;
}

static void LIBUSB_CALL background_complete(struct libusb_transfer *transfer)
{
	struct async_read *read = transfer->user_data;

	read->completed = 1;
	read->ok = (transfer->status == LIBUSB_TRANSFER_COMPLETED &&
		validate_command_reply(transfer->buffer, transfer->actual_length,
				read->expected, read->expected_length, transfer->endpoint)) ||
		(transfer->endpoint == 0x88 &&
			transfer->status == LIBUSB_TRANSFER_TIMED_OUT);
	if (!read->ok || getenv("HS5_REPLAY_VERBOSE")) {
		struct timespec now;

		clock_gettime(CLOCK_MONOTONIC, &now);
		fprintf(stderr, "[%ld.%03ld] background read 0x%02x ended with %s, "
				"%d of %u bytes", (long)now.tv_sec,
				now.tv_nsec / 1000000L, transfer->endpoint,
				libusb_error_name(transfer->status),
				transfer->actual_length, read->expected_length);
		/* One-byte event codes are state, not payload: show them. */
		if (transfer->actual_length == 1 && read->expected_length == 1)
			fprintf(stderr, " event=0x%02x expected=0x%02x",
					transfer->buffer[0], read->expected[0]);
		fputc('\n', stderr);
	}
}

static int wait_background(libusb_context *context)
{
	int ok;

	if (!background_read.transfer)
		return 1;
	while (!background_read.completed) {
		int result = libusb_handle_events(context);
		if (result != LIBUSB_SUCCESS) {
			fprintf(stderr, "background event handling failed: %s\n",
					libusb_strerror(result));
			return 0;
		}
	}
	ok = background_read.ok;
	libusb_free_transfer(background_read.transfer);
	free(background_read.buffer);
	free(background_read.expected);
	memset(&background_read, 0, sizeof(background_read));
	return ok;
}

static int submit_background(libusb_context *context,
		libusb_device_handle *handle, const struct replay_record *record,
		unsigned char *expected)
{
	int result;

	if (!wait_background(context))
		return 0;
	background_read.transfer = libusb_alloc_transfer(0);
	background_read.buffer = malloc(record->expected_length);
	background_read.expected = malloc(record->expected_length);
	if (!background_read.transfer || !background_read.buffer ||
			!background_read.expected) {
		libusb_free_transfer(background_read.transfer);
		free(background_read.buffer);
		free(background_read.expected);
		memset(&background_read, 0, sizeof(background_read));
		return 0;
	}
	memcpy(background_read.expected, expected, record->expected_length);
	background_read.expected_length = record->expected_length;
	libusb_fill_bulk_transfer(background_read.transfer, handle, record->endpoint,
			background_read.buffer, record->expected_length,
			background_complete, &background_read, DEFAULT_TIMEOUT_MS);
	result = libusb_submit_transfer(background_read.transfer);
	if (result != LIBUSB_SUCCESS) {
		fprintf(stderr, "background submit 0x%02x failed: %s\n",
				record->endpoint, libusb_strerror(result));
		background_read.completed = 1;
		background_read.ok = 0;
		wait_background(context);
		return 0;
	}
	return 1;
}

static int perform_record(libusb_device_handle *handle,
		libusb_context *context,
		const struct replay_record *record, unsigned char *payload,
		unsigned char *expected)
{
	unsigned char request_type = 0x40;
	unsigned char *actual = NULL;
	unsigned int timeout = DEFAULT_TIMEOUT_MS;
	int transferred = 0, result;

	if ((record->flags & RECORD_WAIT_FOR_EVENT) && !wait_background(context))
		return 0;
	if ((record->flags & RECORD_PRE_DELAY) && record->kind != 0 &&
			!getenv("HS5_REPLAY_NO_DELAYS")) {
		const char *scale_text = getenv("HS5_REPLAY_DELAY_SCALE");
		double scale = scale_text ? atof(scale_text) : 1.0;
		long ms = (long)(record->index * (scale > 0 ? scale : 1.0));
		const struct timespec delay = { ms / 1000, (ms % 1000) * 1000000L };
		nanosleep(&delay, NULL);
	}
	switch (record->kind) {
	case 0:
		result = libusb_control_transfer(handle, request_type, record->request,
				record->value, record->index, payload, record->payload_length,
				timeout);
		if (result == (int)record->payload_length && record->payload_length == 1 &&
				payload[0] == 0) {
			const struct timespec settle = { 0, 50000000 };
			if (nanosleep(&settle, NULL) != 0)
				return 0;
		}
		return result == (int)record->payload_length;
	case 1:
		result = libusb_bulk_transfer(handle, record->endpoint, payload,
				record->payload_length, &transferred, timeout);
		return result == 0 && transferred == (int)record->payload_length;
	case 2:
		if (record->expected_length == 0)
			return 0;
		if (record->endpoint == 0x88)
			return submit_background(context, handle, record, expected);
		actual = malloc(record->expected_length);
		if (!actual)
			return 0;
		result = libusb_bulk_transfer(handle, record->endpoint, actual,
				record->expected_length, &transferred, timeout);
		if (result == 0 && validate_command_reply(actual, transferred, expected,
					record->expected_length, record->endpoint)) {
			if (data_dump && record->endpoint == 0x86 &&
					fwrite(actual, (size_t)transferred, 1, data_dump) != 1) {
				perror("write data dump");
				free(actual);
				return 0;
			}
			free(actual);
			return 1;
		}
		fprintf(stderr, "bulk read 0x%02x returned %s, %d of %u bytes\n",
				record->endpoint, libusb_strerror(result), transferred,
				record->expected_length);
		free(actual);
		return 0;
	case 3:
		result = libusb_interrupt_transfer(handle, record->endpoint, payload,
				record->payload_length, &transferred, timeout);
		return result == 0 && transferred == (int)record->payload_length;
	case 4:
		if (record->expected_length == 0)
			return 0;
		actual = malloc(record->expected_length);
		if (!actual)
			return 0;
		result = libusb_interrupt_transfer(handle, record->endpoint, actual,
				record->expected_length, &transferred, timeout);
		if (result == 0 && validate_command_reply(actual, transferred, expected,
					record->expected_length, record->endpoint)) {
			free(actual);
			return 1;
		}
		fprintf(stderr, "interrupt read 0x%02x returned %s, %d of %u bytes\n",
				record->endpoint, libusb_strerror(result), transferred,
				record->expected_length);
		free(actual);
		return 0;
	default:
		return 0;
	}
}

static int replay_all(const char *path, libusb_device_handle *handle,
		libusb_context *context)
{
	struct replay_file replay = { 0 };
	uint32_t ordinal = 0, completed = 0;

	if (!open_replay(path, &replay))
		return 0;
	while (replay.remaining-- > 0) {
		struct replay_record record;
		unsigned char *payload = NULL, *expected = NULL;

		ordinal++;
		if (!read_exact(replay.file, &record, sizeof(record))) {
			fprintf(stderr, "Truncated replay at record %" PRIu32 "\n", ordinal);
			fclose(replay.file);
			return 0;
		}
		if (record.payload_length) {
			payload = malloc(record.payload_length);
			if (!payload || !read_exact(replay.file, payload,
						record.payload_length)) {
				free(payload);
				fprintf(stderr, "Cannot read replay payload %" PRIu32 "\n",
						ordinal);
				fclose(replay.file);
				return 0;
			}
		}
		if (record.expected_length) {
			expected = malloc(record.expected_length);
			if (!expected || !read_exact(replay.file, expected,
						record.expected_length)) {
				free(payload);
				free(expected);
				fprintf(stderr, "Cannot read replay expectation %" PRIu32
						"\n", ordinal);
				fclose(replay.file);
				return 0;
			}
		}
		if (getenv("HS5_REPLAY_VERBOSE")) {
			struct timespec now;

			clock_gettime(CLOCK_MONOTONIC, &now);
			fprintf(stderr, "[%ld.%03ld] #%" PRIu32 " kind=%u ep=0x%02x "
					"out=%" PRIu32 " in=%" PRIu32 "\n", (long)now.tv_sec,
					now.tv_nsec / 1000000L, ordinal, record.kind,
					record.endpoint, record.payload_length,
					record.expected_length);
		}
		if (!perform_record(handle, context, &record, payload, expected)) {
			fprintf(stderr, "Replay transfer %" PRIu32 " failed "
					"(endpoint 0x%02x, kind %u)\n", ordinal,
					record.endpoint, record.kind);
			free(payload);
			free(expected);
			fclose(replay.file);
			return 0;
		}
		free(payload);
		free(expected);
		completed++;
	}
	if (!wait_background(context)) {
		fprintf(stderr, "Background transfer failed\n");
		fclose(replay.file);
		return 0;
	}
	if (fgetc(replay.file) != EOF) {
		fprintf(stderr, "Replay file has trailing data\n");
		fclose(replay.file);
		return 0;
	}
	fclose(replay.file);
	printf("Replayed %" PRIu32 " transfers\n", completed);
	return 1;
}

int main(int argc, char **argv)
{
	libusb_context *context = NULL;
	libusb_device_handle *handle = NULL;
	int result = EXIT_FAILURE;

	if (argc != 2 && argc != 3) {
		fprintf(stderr, "Usage: %s PRIVATE_REPLAY_FILE [DATA_DUMP_FILE]\n",
				argv[0]);
		return EXIT_FAILURE;
	}
	if (argc == 3 && !(data_dump = fopen(argv[2], "wb"))) {
		perror("open data dump");
		return EXIT_FAILURE;
	}
	if (libusb_init(&context) != LIBUSB_SUCCESS) {
		fprintf(stderr, "Cannot initialize libusb\n");
		goto cleanup;
	}
	handle = libusb_open_device_with_vid_pid(context, TIEPIE_VENDOR_ID,
			TIEPIE_PRODUCT_ID);
	if (!handle) {
		fprintf(stderr, "Cannot open HS5 device 0e36:001b\n");
		goto cleanup;
	}
	if (!firmware_running(libusb_get_device(handle))) {
		fprintf(stderr, "HS5 is in the FX2 bootloader state (no firmware). "
				"Load it first with hs5-fx2-load.\n");
		goto cleanup;
	}
	/*
	 * Like the official SDK: claim interface 0 and stay in alternate 0, which
	 * holds the six bulk endpoints once the firmware runs. No SET_INTERFACE
	 * and no USB reset.
	 */
	if (libusb_claim_interface(handle, HS5_INTERFACE) != LIBUSB_SUCCESS) {
		fprintf(stderr, "Cannot claim HS5 interface\n");
		goto cleanup;
	}
	result = replay_all(argv[1], handle, context) ? EXIT_SUCCESS : EXIT_FAILURE;

cleanup:
	release_handle(handle);
	libusb_exit(context);
	if (data_dump && fclose(data_dump) != 0) {
		perror("close data dump");
		result = EXIT_FAILURE;
	}
	return result;
}
