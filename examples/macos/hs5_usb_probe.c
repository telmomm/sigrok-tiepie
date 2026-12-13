#include <inttypes.h>
#include <libusb.h>
#include <stdio.h>
#include <stdlib.h>

#define TIEPIE_VENDOR_ID 0x0e36

static const char *speed_name(int speed)
{
	switch (speed) {
	case LIBUSB_SPEED_LOW: return "low";
	case LIBUSB_SPEED_FULL: return "full";
	case LIBUSB_SPEED_HIGH: return "high";
	case LIBUSB_SPEED_SUPER: return "super";
	case LIBUSB_SPEED_SUPER_PLUS: return "super-plus";
	default: return "unknown";
	}
}

/*
 * The HS5 contains a Cypress EZ-USB FX2. Without host-loaded 8051 firmware it
 * presents the FX2 default descriptor: no string descriptors, alternate 0 with
 * no endpoints and alternates 1-3 on EP1/2/4/6/8. Once TiePie firmware runs,
 * it renumerates with strings and a single alternate 0 holding six bulk
 * endpoints. Only the second state accepts the bulk command protocol.
 */
static const char *firmware_state(libusb_device *device,
		const struct libusb_device_descriptor *desc)
{
	struct libusb_config_descriptor *config;
	const char *state = "unknown";

	if (libusb_get_config_descriptor(device, 0, &config) != LIBUSB_SUCCESS)
		return state;
	if (config->bNumInterfaces >= 1) {
		const struct libusb_interface *interface = &config->interface[0];
		const struct libusb_interface_descriptor *alt0 = &interface->altsetting[0];

		if (interface->num_altsetting == 4 && alt0->bNumEndpoints == 0 &&
				desc->iManufacturer == 0 && desc->iProduct == 0)
			state = "fx2-bootloader (no firmware loaded; upload required)";
		else if (interface->num_altsetting == 1 && alt0->bNumEndpoints == 6)
			state = "firmware-running (alternate 0 has 6 endpoints)";
	}
	libusb_free_config_descriptor(config);
	return state;
}

static void print_string(libusb_device_handle *handle, const char *name,
		uint8_t index)
{
	unsigned char text[128];
	int rc;

	if (index == 0) {
		printf("  %s: (none)\n", name);
		return;
	}
	if (!handle) {
		printf("  %s: index %u (device not openable)\n", name, (unsigned)index);
		return;
	}
	rc = libusb_get_string_descriptor_ascii(handle, index, text, sizeof(text));
	if (rc < 0)
		printf("  %s: index %u (%s)\n", name, (unsigned)index,
			libusb_error_name(rc));
	else
		printf("  %s: \"%s\"\n", name, text);
}

static int print_device(libusb_device *device,
		const struct libusb_device_descriptor *desc)
{
	libusb_device_handle *handle = NULL;
	int result = EXIT_SUCCESS;

	printf("TiePie USB device: VID=%04" PRIx16 " PID=%04" PRIx16
		" bcdDevice=%04" PRIx16 " bcdUSB=%04" PRIx16
		" speed=%s configurations=%" PRIu8 "\n",
		desc->idVendor, desc->idProduct, desc->bcdDevice, desc->bcdUSB,
		speed_name(libusb_get_device_speed(device)), desc->bNumConfigurations);
	printf("  Device class=%02x subclass=%02x protocol=%02x max_packet0=%u"
		" bus=%u address=%u\n",
		(unsigned)desc->bDeviceClass, (unsigned)desc->bDeviceSubClass,
		(unsigned)desc->bDeviceProtocol, (unsigned)desc->bMaxPacketSize0,
		(unsigned)libusb_get_bus_number(device),
		(unsigned)libusb_get_device_address(device));
	if (desc->iManufacturer || desc->iProduct || desc->iSerialNumber)
		(void)libusb_open(device, &handle);
	print_string(handle, "Manufacturer", desc->iManufacturer);
	print_string(handle, "Product", desc->iProduct);
	/* Serial numbers are not printed; only whether one is present. */
	printf("  Serial: %s\n", desc->iSerialNumber ? "present (not shown)" : "(none)");
	if (handle)
		libusb_close(handle);
	printf("  Firmware state: %s\n", firmware_state(device, desc));

	for (uint8_t c = 0; c < desc->bNumConfigurations; c++) {
		struct libusb_config_descriptor *config;
		int rc = libusb_get_config_descriptor(device, c, &config);

		if (rc != LIBUSB_SUCCESS) {
			fprintf(stderr, "Cannot read configuration %u: %s\n",
				(unsigned)c, libusb_error_name(rc));
			result = EXIT_FAILURE;
			continue;
		}
		printf("  Configuration value=%u interfaces=%u total_length=%u\n",
			(unsigned)config->bConfigurationValue, (unsigned)config->bNumInterfaces,
			(unsigned)config->wTotalLength);
		for (uint8_t i = 0; i < config->bNumInterfaces; i++) {
			const struct libusb_interface *interface = &config->interface[i];

			for (int a = 0; a < interface->num_altsetting; a++) {
				const struct libusb_interface_descriptor *alt = &interface->altsetting[a];

				printf("    Interface=%u alternate=%u class=%02x subclass=%02x"
					" protocol=%02x endpoints=%u\n",
					(unsigned)alt->bInterfaceNumber, (unsigned)alt->bAlternateSetting,
					(unsigned)alt->bInterfaceClass, (unsigned)alt->bInterfaceSubClass,
					(unsigned)alt->bInterfaceProtocol, (unsigned)alt->bNumEndpoints);
				for (uint8_t e = 0; e < alt->bNumEndpoints; e++) {
					const struct libusb_endpoint_descriptor *ep = &alt->endpoint[e];

					printf("      Endpoint=%02x attributes=%02x max_packet=%u interval=%u\n",
						(unsigned)ep->bEndpointAddress, (unsigned)ep->bmAttributes,
						(unsigned)ep->wMaxPacketSize, (unsigned)ep->bInterval);
				}
			}
		}
		libusb_free_config_descriptor(config);
	}
	return result;
}

int main(void)
{
	libusb_context *context = NULL;
	libusb_device **devices = NULL;
	ssize_t count;
	int found = 0, result = EXIT_SUCCESS;
	int rc = libusb_init(&context);

	if (rc != LIBUSB_SUCCESS) {
		fprintf(stderr, "Cannot initialize libusb: %s\n", libusb_error_name(rc));
		return EXIT_FAILURE;
	}
	count = libusb_get_device_list(context, &devices);
	if (count < 0) {
		fprintf(stderr, "Cannot enumerate USB devices: %s\n", libusb_error_name((int)count));
		result = EXIT_FAILURE;
		goto cleanup;
	}
	for (ssize_t i = 0; i < count; i++) {
		struct libusb_device_descriptor desc;

		rc = libusb_get_device_descriptor(devices[i], &desc);
		if (rc != LIBUSB_SUCCESS) {
			fprintf(stderr, "Cannot read USB device descriptor: %s\n", libusb_error_name(rc));
			result = EXIT_FAILURE;
			continue;
		}
		if (desc.idVendor != TIEPIE_VENDOR_ID)
			continue;
		found++;
		if (print_device(devices[i], &desc) != EXIT_SUCCESS)
			result = EXIT_FAILURE;
	}
	if (!found) {
		fprintf(stderr, "No TiePie USB devices found\n");
		result = EXIT_FAILURE;
	}
	if (fflush(stdout) != 0) {
		perror("write USB descriptors");
		result = EXIT_FAILURE;
	}
cleanup:
	if (devices)
		libusb_free_device_list(devices, 1);
	libusb_exit(context);
	return result;
}
