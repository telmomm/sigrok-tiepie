/*
 * Load private EZ-USB FX2 8051 firmware into a TiePie HS5 and wait for it to
 * renumerate.
 *
 * The HS5 enumerates with the Cypress FX2 default descriptor (no strings,
 * alternate 0 without endpoints) until host software uploads firmware to its
 * RAM. This program mirrors libsigrok's ezusb_reset()/ezusb_install_firmware():
 * CPUCS (0xE600) = 1, vendor request 0xA0 writes in 4 KiB chunks from address
 * 0, CPUCS = 0. It then waits for the device to reappear with its firmware
 * descriptor (one alternate 0 with six bulk endpoints).
 *
 * The firmware image is TiePie's and must stay out of the repository. Produce
 * it locally with research/usb_fx2_firmware_extract.py from a cold-plug trace.
 */
#define _POSIX_C_SOURCE 200809L
#include <libusb.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define TIEPIE_VENDOR_ID 0x0e36
#define TIEPIE_PRODUCT_ID 0x001b
#define FX2_REQUEST_FIRMWARE 0xa0
#define FX2_CPUCS 0xe600
#define FX2_RAM_SIZE 0x4000
#define CHUNK_SIZE 4096
#define CONTROL_TIMEOUT_MS 1000
#define RENUM_TIMEOUT_MS 5000
#define RENUM_POLL_MS 100

enum fw_state { STATE_ABSENT, STATE_BOOTLOADER, STATE_RUNNING, STATE_OTHER };

static void sleep_ms(long ms)
{
	struct timespec delay = { ms / 1000, (ms % 1000) * 1000000L };
	nanosleep(&delay, NULL);
}

static enum fw_state classify(libusb_device *device)
{
	struct libusb_device_descriptor desc;
	struct libusb_config_descriptor *config;
	enum fw_state state = STATE_OTHER;

	if (libusb_get_device_descriptor(device, &desc) != LIBUSB_SUCCESS)
		return STATE_OTHER;
	if (libusb_get_config_descriptor(device, 0, &config) != LIBUSB_SUCCESS)
		return STATE_OTHER;
	if (config->bNumInterfaces >= 1) {
		const struct libusb_interface *interface = &config->interface[0];
		uint8_t endpoints = interface->altsetting[0].bNumEndpoints;

		if (interface->num_altsetting == 4 && endpoints == 0 &&
				desc.iProduct == 0)
			state = STATE_BOOTLOADER;
		else if (interface->num_altsetting == 1 && endpoints == 6)
			state = STATE_RUNNING;
	}
	libusb_free_config_descriptor(config);
	return state;
}

/* Returns the state of the single attached HS5; *out gets a new reference. */
static enum fw_state find_hs5(libusb_context *context, libusb_device **out)
{
	libusb_device **list;
	enum fw_state state = STATE_ABSENT;
	int found = 0;
	ssize_t count = libusb_get_device_list(context, &list);

	if (out)
		*out = NULL;
	for (ssize_t i = 0; i < count; i++) {
		struct libusb_device_descriptor desc;

		if (libusb_get_device_descriptor(list[i], &desc) != LIBUSB_SUCCESS ||
				desc.idVendor != TIEPIE_VENDOR_ID ||
				desc.idProduct != TIEPIE_PRODUCT_ID)
			continue;
		if (++found > 1) {
			fprintf(stderr, "More than one HS5 attached; connect only one\n");
			state = STATE_OTHER;
			if (out && *out) {
				libusb_unref_device(*out);
				*out = NULL;
			}
			break;
		}
		state = classify(list[i]);
		if (out)
			*out = libusb_ref_device(list[i]);
	}
	if (count >= 0)
		libusb_free_device_list(list, 1);
	return state;
}

static int cpucs(libusb_device_handle *handle, uint8_t hold)
{
	int rc = libusb_control_transfer(handle, LIBUSB_REQUEST_TYPE_VENDOR |
			LIBUSB_ENDPOINT_OUT, FX2_REQUEST_FIRMWARE, FX2_CPUCS, 0,
			&hold, 1, CONTROL_TIMEOUT_MS);

	if (rc != 1) {
		fprintf(stderr, "CPUCS=%u failed: %s\n", (unsigned)hold,
				rc < 0 ? libusb_error_name(rc) : "short transfer");
		return 0;
	}
	return 1;
}

static unsigned char *read_image(const char *path, size_t *length)
{
	FILE *file = fopen(path, "rb");
	unsigned char *image;

	if (!file) {
		perror(path);
		return NULL;
	}
	image = malloc(FX2_RAM_SIZE + 1);
	*length = image ? fread(image, 1, FX2_RAM_SIZE + 1, file) : 0;
	if (!image || ferror(file)) {
		fprintf(stderr, "Cannot read firmware image\n");
		free(image);
		image = NULL;
	} else if (*length == 0 || *length > FX2_RAM_SIZE) {
		fprintf(stderr, "Firmware image must be 1..%d bytes, got %zu%s\n",
				FX2_RAM_SIZE, *length, *length > FX2_RAM_SIZE ? "+" : "");
		free(image);
		image = NULL;
	}
	fclose(file);
	return image;
}

static int upload(libusb_device *device, const unsigned char *image, size_t length)
{
	libusb_device_handle *handle;
	int rc, ok = 0;

	rc = libusb_open(device, &handle);
	if (rc != LIBUSB_SUCCESS) {
		fprintf(stderr, "Cannot open HS5: %s\n", libusb_error_name(rc));
		return 0;
	}
	if (!cpucs(handle, 1))
		goto out;
	for (size_t offset = 0; offset < length; offset += CHUNK_SIZE) {
		size_t chunk = length - offset < CHUNK_SIZE ? length - offset : CHUNK_SIZE;

		rc = libusb_control_transfer(handle, LIBUSB_REQUEST_TYPE_VENDOR |
				LIBUSB_ENDPOINT_OUT, FX2_REQUEST_FIRMWARE, (uint16_t)offset,
				0, (unsigned char *)image + offset, (uint16_t)chunk,
				CONTROL_TIMEOUT_MS);
		if (rc != (int)chunk) {
			fprintf(stderr, "RAM write at 0x%04zx failed: %s\n", offset,
					rc < 0 ? libusb_error_name(rc) : "short transfer");
			goto out;
		}
	}
	/* Releasing the 8051 makes the firmware disconnect and renumerate. */
	ok = cpucs(handle, 0);
out:
	libusb_close(handle);
	return ok;
}

int main(int argc, char **argv)
{
	libusb_context *context = NULL;
	libusb_device *device = NULL;
	unsigned char *image = NULL;
	size_t length = 0;
	enum fw_state state;
	int force = 0, result = EXIT_FAILURE;

	if (argc == 3 && strcmp(argv[1], "--force") == 0) {
		force = 1;
		argv++;
		argc--;
	}
	if (argc != 2) {
		fprintf(stderr, "Usage: %s [--force] PRIVATE_FX2_IMAGE\n", argv[0]);
		return EXIT_FAILURE;
	}
	if (!(image = read_image(argv[1], &length)))
		return EXIT_FAILURE;
	if (libusb_init(&context) != LIBUSB_SUCCESS) {
		fprintf(stderr, "Cannot initialize libusb\n");
		goto cleanup;
	}
	state = find_hs5(context, &device);
	switch (state) {
	case STATE_ABSENT:
		fprintf(stderr, "No HS5 0e36:001b found\n");
		goto cleanup;
	case STATE_RUNNING:
		if (!force) {
			printf("HS5 firmware already running; nothing to do "
					"(use --force to reload)\n");
			result = EXIT_SUCCESS;
			goto cleanup;
		}
		break;
	case STATE_BOOTLOADER:
		break;
	default:
		if (!force) {
			fprintf(stderr, "HS5 descriptor not recognized; refusing to "
					"upload without --force\n");
			goto cleanup;
		}
	}
	printf("Uploading %zu bytes of FX2 firmware...\n", length);
	if (!upload(device, image, length))
		goto cleanup;
	libusb_unref_device(device);
	device = NULL;

	for (int waited = 0; waited <= RENUM_TIMEOUT_MS; waited += RENUM_POLL_MS) {
		sleep_ms(RENUM_POLL_MS);
		state = find_hs5(context, NULL);
		if (state == STATE_RUNNING) {
			printf("HS5 renumerated with firmware descriptor after ~%d ms\n",
					waited + RENUM_POLL_MS);
			result = EXIT_SUCCESS;
			goto cleanup;
		}
	}
	fprintf(stderr, "HS5 did not renumerate with the firmware descriptor "
			"within %d ms (last state %d)\n", RENUM_TIMEOUT_MS, (int)state);

cleanup:
	if (device)
		libusb_unref_device(device);
	free(image);
	if (context)
		libusb_exit(context);
	return result;
}
