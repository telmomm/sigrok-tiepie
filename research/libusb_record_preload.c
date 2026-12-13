/*
 * LD_PRELOAD recorder for libusb transfers made by the TiePie SDK on Linux.
 *
 * Unlike libusb_trace_preload.c this records payloads, so it replaces a root
 * usbmon capture for replay export. Output goes to the file named by
 * HS5_RECORD (created mode 0600); nothing is printed. The file contains the
 * SDK's USB data and must stay private.
 *
 * Build on Linux:
 *   cc -shared -fPIC -O2 -Wall -Wextra -I/usr/include/libusb-1.0 \
 *      libusb_record_preload.c -o libusb_record_preload.so -ldl -lpthread
 * Use:
 *   HS5_RECORD=$HOME/private/run.usbrec \
 *   LD_PRELOAD=$PWD/libusb_record_preload.so ./hs5-sdk-block SERIAL --awg
 *
 * Record layout (little-endian), see research/libusb_record_to_replay.py:
 *   "HS5U" magic once, then per event:
 *   u8 kind (1 control, 2 bulk, 3 interrupt, 4 async submit, 5 async done,
 *            6 async cancel), u8 endpoint, u8 request_type, u8 request,
 *   u16 value, u16 index, i32 result (bytes or libusb status),
 *   u32 out_length, u32 in_length, u64 start_us, u64 end_us, u64 id,
 *   then out_length bytes, then in_length bytes.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <libusb.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

enum { EV_CONTROL = 1, EV_BULK, EV_INTERRUPT, EV_SUBMIT, EV_DONE, EV_CANCEL };

struct __attribute__((packed)) event_header {
	uint8_t kind, endpoint, request_type, request;
	uint16_t value, index;
	int32_t result;
	uint32_t out_length, in_length;
	uint64_t start_us, end_us, id;
};

#define MAX_WRAPPED 1024
struct wrapped {
	struct libusb_transfer *transfer;
	libusb_transfer_cb_fn callback;
	uint64_t submit_us;
};

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static FILE *output;
static int output_failed;
static struct wrapped wrapped[MAX_WRAPPED];

static uint64_t now_us(void)
{
	struct timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);
	return (uint64_t)now.tv_sec * 1000000u + (uint64_t)now.tv_nsec / 1000u;
}

/* Called with lock held. */
static FILE *recorder(void)
{
	const char *path;
	int fd;

	if (output || output_failed)
		return output;
	path = getenv("HS5_RECORD");
	fd = path ? open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600) : -1;
	if (fd < 0 || !(output = fdopen(fd, "wb")) ||
			fwrite("HS5U", 4, 1, output) != 1) {
		output_failed = 1;
		if (fd >= 0 && !output)
			close(fd);
		output = NULL;
	}
	return output;
}

static void record(uint8_t kind, uint8_t endpoint, uint8_t request_type,
		uint8_t request, uint16_t value, uint16_t index, int32_t result,
		const void *out, uint32_t out_length, const void *in,
		uint32_t in_length, uint64_t start_us, uint64_t end_us, uint64_t id)
{
	struct event_header header = {
		kind, endpoint, request_type, request, value, index, result,
		out ? out_length : 0, in ? in_length : 0, start_us, end_us, id,
	};
	FILE *file;

	pthread_mutex_lock(&lock);
	file = recorder();
	if (file) {
		fwrite(&header, sizeof(header), 1, file);
		if (header.out_length)
			fwrite(out, header.out_length, 1, file);
		if (header.in_length)
			fwrite(in, header.in_length, 1, file);
		fflush(file);
	}
	pthread_mutex_unlock(&lock);
}

#define NEXT(name) \
	static __typeof__(&name) next_##name; \
	if (!next_##name) next_##name = (__typeof__(&name))dlsym(RTLD_NEXT, #name)

int libusb_control_transfer(libusb_device_handle *handle, uint8_t request_type,
		uint8_t request, uint16_t value, uint16_t index, unsigned char *data,
		uint16_t length, unsigned int timeout)
{
	uint64_t start = now_us();
	int result, in = request_type & LIBUSB_ENDPOINT_IN;

	NEXT(libusb_control_transfer);
	result = next_libusb_control_transfer(handle, request_type, request, value,
			index, data, length, timeout);
	record(EV_CONTROL, 0, request_type, request, value, index, result,
			in ? NULL : data, length, in ? data : NULL,
			in && result > 0 ? (uint32_t)result : 0, start, now_us(), 0);
	return result;
}

static int sync_transfer(uint8_t kind, int interrupt,
		libusb_device_handle *handle, unsigned char endpoint,
		unsigned char *data, int length, int *transferred,
		unsigned int timeout)
{
	uint64_t start = now_us();
	int result, done = 0, in = endpoint & LIBUSB_ENDPOINT_IN;

	if (interrupt) {
		NEXT(libusb_interrupt_transfer);
		result = next_libusb_interrupt_transfer(handle, endpoint, data,
				length, &done, timeout);
	} else {
		NEXT(libusb_bulk_transfer);
		result = next_libusb_bulk_transfer(handle, endpoint, data, length,
				&done, timeout);
	}
	if (transferred)
		*transferred = done;
	record(kind, endpoint, 0, 0, 0, 0, result == 0 ? done : result,
			in ? NULL : data, (uint32_t)length, in ? data : NULL,
			in ? (uint32_t)done : 0, start, now_us(), 0);
	return result;
}

int libusb_bulk_transfer(libusb_device_handle *handle, unsigned char endpoint,
		unsigned char *data, int length, int *transferred,
		unsigned int timeout)
{
	return sync_transfer(EV_BULK, 0, handle, endpoint, data, length,
			transferred, timeout);
}

int libusb_interrupt_transfer(libusb_device_handle *handle,
		unsigned char endpoint, unsigned char *data, int length,
		int *transferred, unsigned int timeout)
{
	return sync_transfer(EV_INTERRUPT, 1, handle, endpoint, data, length,
			transferred, timeout);
}

static void LIBUSB_CALL completed(struct libusb_transfer *transfer)
{
	libusb_transfer_cb_fn callback = NULL;
	uint64_t submitted = 0;
	int in = transfer->endpoint & LIBUSB_ENDPOINT_IN;

	pthread_mutex_lock(&lock);
	for (int i = 0; i < MAX_WRAPPED; i++)
		if (wrapped[i].transfer == transfer) {
			callback = wrapped[i].callback;
			submitted = wrapped[i].submit_us;
			wrapped[i].transfer = NULL;
			break;
		}
	pthread_mutex_unlock(&lock);
	record(EV_DONE, transfer->endpoint, transfer->type, 0, 0, 0,
			transfer->status == LIBUSB_TRANSFER_COMPLETED ?
				transfer->actual_length : -(int32_t)transfer->status - 100,
			NULL, 0, in ? transfer->buffer : NULL,
			in ? (uint32_t)transfer->actual_length : 0, submitted, now_us(),
			(uint64_t)(uintptr_t)transfer);
	transfer->callback = callback;
	if (callback)
		callback(transfer);
}

int libusb_submit_transfer(struct libusb_transfer *transfer)
{
	uint64_t start = now_us();
	int result, slot = -1, in = transfer->endpoint & LIBUSB_ENDPOINT_IN;

	NEXT(libusb_submit_transfer);
	pthread_mutex_lock(&lock);
	if (transfer->callback != completed) {
		for (int i = 0; i < MAX_WRAPPED && slot < 0; i++)
			if (!wrapped[i].transfer)
				slot = i;
		if (slot >= 0) {
			wrapped[slot].transfer = transfer;
			wrapped[slot].callback = transfer->callback;
			wrapped[slot].submit_us = start;
			transfer->callback = completed;
		}
	}
	pthread_mutex_unlock(&lock);
	record(EV_SUBMIT, transfer->endpoint, transfer->type, 0, 0, 0,
			transfer->length, in ? NULL : transfer->buffer,
			(uint32_t)transfer->length, NULL, 0, start, start,
			(uint64_t)(uintptr_t)transfer);
	result = next_libusb_submit_transfer(transfer);
	if (result != 0 && slot >= 0) {
		pthread_mutex_lock(&lock);
		transfer->callback = wrapped[slot].callback;
		wrapped[slot].transfer = NULL;
		pthread_mutex_unlock(&lock);
	}
	return result;
}

int libusb_cancel_transfer(struct libusb_transfer *transfer)
{
	NEXT(libusb_cancel_transfer);
	record(EV_CANCEL, transfer->endpoint, transfer->type, 0, 0, 0, 0, NULL, 0,
			NULL, 0, now_us(), now_us(), (uint64_t)(uintptr_t)transfer);
	return next_libusb_cancel_transfer(transfer);
}
