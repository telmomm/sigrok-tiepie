#import <Foundation/Foundation.h>
#import <IOKit/IOKitLib.h>
#import <IOUSBHost/IOUSBHost.h>
#import <mach/mach.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
	uint8_t kind;
	uint8_t endpoint;
	uint8_t request;
	uint8_t reserved;
	uint16_t value;
	uint16_t index;
	uint32_t payload_length;
	uint32_t expected_length;
} replay_record_t;

typedef struct {
	IOUSBHostInterface *interface;
	IOUSBHostPipe *pipes[6];
	uint8_t addresses[6];
} hs5_transport_t;

static int find_service(io_service_t *service)
{
	CFMutableDictionaryRef matching = [IOUSBHostInterface
		createMatchingDictionaryWithVendorID:@(0x0e36)
		productID:@(0x001b)
		bcdDevice:nil
		interfaceNumber:@(0)
		configurationValue:@(1)
		interfaceClass:nil
		interfaceSubclass:nil
		interfaceProtocol:nil
		speed:nil
		productIDArray:nil];
	if (!matching)
		return 0;
	*service = IOServiceGetMatchingService(kIOMainPortDefault, matching);
	return *service != 0;
}

static void transport_close(hs5_transport_t *transport)
{
	for (size_t index = 0; index < 6; index++)
		transport->pipes[index] = nil;
	if (transport->interface) {
		[transport->interface destroy];
		transport->interface = nil;
	}
	memset(transport->addresses, 0, sizeof(transport->addresses));
}

static int transport_open(hs5_transport_t *transport)
{
	NSError *error = nil;
	io_service_t service = 0;
	static const uint8_t endpoints[] = { 0x01, 0x81, 0x02, 0x04, 0x86, 0x88 };

	transport_close(transport);
	if (!find_service(&service)) {
		fprintf(stderr, "Cannot find HS5 IOUSBHost interface\n");
		return 0;
	}
	transport->interface = [[IOUSBHostInterface alloc]
		initWithIOService:service
		options:IOUSBHostObjectInitOptionsNone
		queue:dispatch_get_main_queue()
		error:&error
		interestHandler:nil];
	IOObjectRelease(service);
	if (!transport->interface) {
		fprintf(stderr, "Cannot open HS5 IOUSBHost interface: %s\n",
				[[error localizedDescription] UTF8String]);
		return 0;
	}
	if (![transport->interface setIdleTimeout:60 error:&error]) {
		fprintf(stderr, "Cannot disable short idle suspend: %s\n",
				[[error localizedDescription] UTF8String]);
		return 0;
	}
	if (!getenv("HS5_SKIP_ALT") &&
			![transport->interface selectAlternateSetting:1 error:&error]) {
		fprintf(stderr, "Cannot select alternate setting 1: %s\n",
				[[error localizedDescription] UTF8String]);
		return 0;
	}
	for (size_t index = 0; index < sizeof(endpoints); index++) {
		transport->addresses[index] = endpoints[index];
		transport->pipes[index] = [transport->interface
			copyPipeWithAddress:endpoints[index] error:&error];
		if (!transport->pipes[index]) {
			fprintf(stderr, "Cannot open endpoint 0x%02x: %s\n",
					endpoints[index],
					[[error localizedDescription] UTF8String]);
			return 0;
		}
	}
	return 1;
}

static IOUSBHostPipe *pipe_for(hs5_transport_t *transport, uint8_t endpoint)
{
	for (size_t index = 0; index < 6; index++)
		if (transport->addresses[index] == endpoint)
			return transport->pipes[index];
	return nil;
}

static int send_control(hs5_transport_t *transport,
		const replay_record_t *record, const uint8_t *payload)
{
	NSError *error = nil;
	NSUInteger transferred = 0;
	NSMutableData *data = [NSMutableData dataWithBytes:payload
		length:record->payload_length];
	IOUSBDeviceRequest request = { 0 };

	request.bmRequestType = kIOUSBDeviceRequestTypeVendor |
		kIOUSBDeviceRequestDirectionOut |
		kIOUSBDeviceRequestRecipientDevice;
	request.bRequest = record->request;
	request.wValue = record->value;
	request.wIndex = record->index;
	request.wLength = record->payload_length;
	if (![transport->interface sendDeviceRequest:request data:data
			bytesTransferred:&transferred completionTimeout:5 error:&error] ||
			transferred != record->payload_length) {
		fprintf(stderr, "Control request 0x%02x failed: %s (%lu bytes)\n",
				record->request, [[error localizedDescription] UTF8String],
				(unsigned long)transferred);
		return 0;
	}
	return 1;
}

static int restore_device_alt_zero(hs5_transport_t *transport)
{
	NSError *error = nil;
	IOUSBDeviceRequest request = { 0 };

	request.bmRequestType = kIOUSBDeviceRequestDirectionOut |
		kIOUSBDeviceRequestTypeStandard |
		kIOUSBDeviceRequestRecipientInterface;
	request.bRequest = 0x0b;
	request.wValue = 0;
	request.wIndex = 0;
	request.wLength = 0;
	if (![transport->interface sendDeviceRequest:request data:nil
			bytesTransferred:nil completionTimeout:1 error:&error]) {
		fprintf(stderr, "Cannot restore device alternate 0: %s\n",
				[[error localizedDescription] UTF8String]);
		return 0;
	}
	return 1;
}

static int send_pipe(hs5_transport_t *transport, const replay_record_t *record,
		const uint8_t *payload)
{
	NSError *error = nil;
	NSUInteger transferred = 0;
	IOUSBHostPipe *pipe = pipe_for(transport, record->endpoint);
	NSMutableData *data;

	if (!pipe) {
		fprintf(stderr, "Endpoint 0x%02x is unavailable\n",
				record->endpoint);
		return 0;
	}
	data = [NSMutableData dataWithLength:MAX(record->expected_length,
			record->payload_length)];
	if (record->payload_length)
		[data replaceBytesInRange:NSMakeRange(0, record->payload_length)
			withBytes:payload length:record->payload_length];
	if (![pipe sendIORequestWithData:data bytesTransferred:&transferred
			completionTimeout:5 error:&error]) {
		fprintf(stderr, "Pipe 0x%02x failed: %s (%lu/%u bytes)\n",
				record->endpoint, [[error localizedDescription] UTF8String],
				(unsigned long)transferred,
				MAX(record->expected_length, record->payload_length));
		return 0;
	}
	return transferred == MAX(record->expected_length,
			record->payload_length);
}

static int run_replay(const char *path)
{
	FILE *file = fopen(path, "rb");
	hs5_transport_t transport = { 0 };
	char magic[4];
	uint32_t version, count;
	int result = 0;

	if (!file) {
		perror("open replay");
		return 0;
	}
	if (fread(magic, 4, 1, file) != 1 || memcmp(magic, "HS5R", 4) ||
			fread(&version, 4, 1, file) != 1 ||
			fread(&count, 4, 1, file) != 1 ||
			version != 1 || count == 0 ||
			!transport_open(&transport)) {
		fprintf(stderr, "Cannot initialize replay\n");
		goto cleanup;
	}
	if (!restore_device_alt_zero(&transport))
		goto cleanup;
	for (uint32_t ordinal = 1; ordinal <= count; ordinal++) {
		replay_record_t record;
		uint8_t *payload = NULL;
		uint8_t *expected = NULL;
		int ok = 0;

		if (fread(&record, sizeof(record), 1, file) != 1)
			goto truncated;
		payload = calloc(MAX(record.payload_length, 1), 1);
		expected = calloc(MAX(record.expected_length, 1), 1);
		if (!payload || !expected ||
				fread(payload, record.payload_length, 1, file) !=
					(record.payload_length ? 1 : 0) ||
				fread(expected, record.expected_length, 1, file) !=
					(record.expected_length ? 1 : 0))
			goto truncated;
		if (record.kind == 0) {
			ok = send_control(&transport, &record, payload);
			if (ok && record.payload_length == 1 && payload[0] == 0) {
				usleep(1000000);
				transport_close(&transport);
				if (!transport_open(&transport) ||
						!restore_device_alt_zero(&transport))
					goto operation_failed;
			}
		} else if (record.endpoint == 0x88 && record.kind == 2) {
			ok = 1;
		} else {
			ok = send_pipe(&transport, &record, payload);
		}
		free(payload);
		free(expected);
		if (!ok)
			goto operation_failed;
		continue;

truncated:
		free(payload);
		free(expected);
		fprintf(stderr, "Truncated replay at transfer %u\n", ordinal);
		goto cleanup;
operation_failed:
		free(payload);
		free(expected);
		fprintf(stderr, "Replay failed at transfer %u\n", ordinal);
		goto cleanup;
	}
	result = 1;
	fprintf(stdout, "IOUSBHost replayed %u transfers\n", count);

cleanup:
	transport_close(&transport);
	fclose(file);
	return result;
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		if (argc != 2) {
			fprintf(stderr, "Usage: %s PRIVATE_REPLAY_FILE\n", argv[0]);
			return EXIT_FAILURE;
		}
		return run_replay(argv[1]) ? EXIT_SUCCESS : EXIT_FAILURE;
	}
}
