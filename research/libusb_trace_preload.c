#define _GNU_SOURCE
#include <dlfcn.h>
#include <libusb.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

static uint64_t monotonic_ms(void)
{
	struct timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return (uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000;
}

static const char *kind_name(uint8_t type)
{
	switch (type) {
	case LIBUSB_TRANSFER_TYPE_CONTROL: return "control";
	case LIBUSB_TRANSFER_TYPE_ISOCHRONOUS: return "isochronous";
	case LIBUSB_TRANSFER_TYPE_BULK: return "bulk";
	case LIBUSB_TRANSFER_TYPE_INTERRUPT: return "interrupt";
	default: return "unknown";
	}
}

int libusb_claim_interface(libusb_device_handle *handle, int interface_number)
{
	static int (*next)(libusb_device_handle *, int);
	int result;
	if (!next)
		next = dlsym(RTLD_NEXT, "libusb_claim_interface");
	result = next(handle, interface_number);
	fprintf(stderr, "LIBUSB_TRACE %llu claim interface=%d result=%d\n",
			(unsigned long long)monotonic_ms(), interface_number, result);
	return result;
}

int libusb_release_interface(libusb_device_handle *handle, int interface_number)
{
	static int (*next)(libusb_device_handle *, int);
	int result;
	if (!next)
		next = dlsym(RTLD_NEXT, "libusb_release_interface");
	result = next(handle, interface_number);
	fprintf(stderr, "LIBUSB_TRACE %llu release interface=%d result=%d\n",
			(unsigned long long)monotonic_ms(), interface_number, result);
	return result;
}

int libusb_control_transfer(libusb_device_handle *handle, uint8_t request_type,
		uint8_t request, uint16_t value, uint16_t index, unsigned char *data,
		uint16_t length, unsigned int timeout)
{
	static int (*next)(libusb_device_handle *, uint8_t, uint8_t, uint16_t,
			uint16_t, unsigned char *, uint16_t, unsigned int);
	int result;
	if (!next)
		next = dlsym(RTLD_NEXT, "libusb_control_transfer");
	fprintf(stderr, "LIBUSB_TRACE %llu control begin type=0x%02x request=0x%02x "
			"value=0x%04x index=0x%04x length=%u timeout=%u\n",
			(unsigned long long)monotonic_ms(), request_type, request, value,
			index, length, timeout);
	result = next(handle, request_type, request, value, index, data, length,
			timeout);
	fprintf(stderr, "LIBUSB_TRACE %llu control end result=%d\n",
			(unsigned long long)monotonic_ms(), result);
	return result;
}

int libusb_bulk_transfer(libusb_device_handle *handle, unsigned char endpoint,
		unsigned char *data, int length, int *transferred,
		unsigned int timeout)
{
	static int (*next)(libusb_device_handle *, unsigned char, unsigned char *,
			int, int *, unsigned int);
	int result;
	if (!next)
		next = dlsym(RTLD_NEXT, "libusb_bulk_transfer");
	fprintf(stderr, "LIBUSB_TRACE %llu bulk begin endpoint=0x%02x length=%d "
			"timeout=%u\n", (unsigned long long)monotonic_ms(), endpoint,
			length, timeout);
	result = next(handle, endpoint, data, length, transferred, timeout);
	fprintf(stderr, "LIBUSB_TRACE %llu bulk end endpoint=0x%02x result=%d "
			"transferred=%d\n", (unsigned long long)monotonic_ms(), endpoint,
			result, result == 0 && transferred ? *transferred : -1);
	return result;
}

int libusb_interrupt_transfer(libusb_device_handle *handle,
		unsigned char endpoint, unsigned char *data, int length,
		int *transferred, unsigned int timeout)
{
	static int (*next)(libusb_device_handle *, unsigned char, unsigned char *,
			int, int *, unsigned int);
	int result;
	if (!next)
		next = dlsym(RTLD_NEXT, "libusb_interrupt_transfer");
	fprintf(stderr, "LIBUSB_TRACE %llu interrupt begin endpoint=0x%02x "
			"length=%d timeout=%u\n",
			(unsigned long long)monotonic_ms(), endpoint, length, timeout);
	result = next(handle, endpoint, data, length, transferred, timeout);
	fprintf(stderr, "LIBUSB_TRACE %llu interrupt end endpoint=0x%02x result=%d "
			"transferred=%d\n", (unsigned long long)monotonic_ms(), endpoint,
			result, result == 0 && transferred ? *transferred : -1);
	return result;
}

int libusb_submit_transfer(struct libusb_transfer *transfer)
{
	static int (*next)(struct libusb_transfer *);
	int result;
	if (!next)
		next = dlsym(RTLD_NEXT, "libusb_submit_transfer");
	fprintf(stderr, "LIBUSB_TRACE %llu submit type=%s endpoint=0x%02x "
			"length=%d timeout=%u\n",
			(unsigned long long)monotonic_ms(), kind_name(transfer->type),
			transfer->endpoint, transfer->length, transfer->timeout);
	result = next(transfer);
	fprintf(stderr, "LIBUSB_TRACE %llu submitted result=%d\n",
			(unsigned long long)monotonic_ms(), result);
	return result;
}

int libusb_cancel_transfer(struct libusb_transfer *transfer)
{
	static int (*next)(struct libusb_transfer *);
	int result;
	if (!next)
		next = dlsym(RTLD_NEXT, "libusb_cancel_transfer");
	fprintf(stderr, "LIBUSB_TRACE %llu cancel type=%s endpoint=0x%02x\n",
			(unsigned long long)monotonic_ms(), kind_name(transfer->type),
			transfer->endpoint);
	result = next(transfer);
	return result;
}
