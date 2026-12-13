#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <inttypes.h>
#include <libtiepie-hw.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "hs5_marker.h"

static volatile sig_atomic_t interrupted;

static void handle_interrupt(int signal_number)
{
	(void)signal_number;
	interrupted = 1;
}

static int install_signal_handlers(void)
{
	struct sigaction action = { 0 };

	action.sa_handler = handle_interrupt;
	sigemptyset(&action.sa_mask);
	if (sigaction(SIGINT, &action, NULL) != 0 ||
			sigaction(SIGTERM, &action, NULL) != 0) {
		perror("install signal handlers");
		return 0;
	}
	action.sa_handler = SIG_IGN;
	if (sigaction(SIGPIPE, &action, NULL) != 0) {
		perror("ignore SIGPIPE");
		return 0;
	}
	return 1;
}

static int check_status(const char *operation, int allow_adjustment)
{
	tiepie_hw_status status = tiepie_hw_get_last_status();

	if (status == TIEPIE_HW_STATUS_SUCCESS)
		return 1;
	if (allow_adjustment && (status == TIEPIE_HW_STATUS_VALUE_MODIFIED ||
			status == TIEPIE_HW_STATUS_VALUE_CLIPPED)) {
		fprintf(stderr, "%s adjusted by SDK (status %d)\n", operation, (int)status);
		return 1;
	}
	fprintf(stderr, "%s failed (TiePie status %d)\n", operation, (int)status);
	return 0;
}

static int disable_generator_output(tiepie_hw_handle generator)
{
	tiepie_hw_bool enabled =
		tiepie_hw_generator_set_output_enable(generator, TIEPIE_HW_BOOL_FALSE);

	if (!check_status("disable generator output", 0))
		return 0;
	if (enabled) {
		fprintf(stderr, "Generator output is still enabled\n");
		return 0;
	}
	return 1;
}

static int start_generator(tiepie_hw_handle generator, int *start_attempted)
{
	double frequency, amplitude, offset;
	tiepie_hw_bool running;

	if (!disable_generator_output(generator))
		return 0;
	running = tiepie_hw_generator_is_running(generator);
	if (!check_status("read generator state", 0))
		return 0;
	if (running) {
		tiepie_hw_bool stopped = tiepie_hw_generator_stop(generator);
		if (!check_status("stop existing generator", 0))
			return 0;
		if (!stopped) {
			fprintf(stderr, "Existing generator did not stop\n");
			return 0;
		}
	}
	tiepie_hw_generator_set_signal_type(generator, TIEPIE_HW_ST_SINE);
	if (!check_status("set generator waveform", 0))
		return 0;
	tiepie_hw_generator_set_mode(generator, TIEPIE_HW_GM_CONTINUOUS);
	if (!check_status("set generator mode", 0))
		return 0;
	tiepie_hw_generator_set_frequency(generator, 1000.0);
	if (!check_status("set generator frequency", 1))
		return 0;
	tiepie_hw_generator_set_offset(generator, 0.0);
	if (!check_status("set generator offset", 1))
		return 0;
	tiepie_hw_generator_set_amplitude(generator, 0.5);
	if (!check_status("set generator amplitude", 1))
		return 0;

	uint32_t waveform = tiepie_hw_generator_get_signal_type(generator);
	if (!check_status("read generator waveform", 0))
		return 0;
	uint64_t mode = tiepie_hw_generator_get_mode(generator);
	if (!check_status("read generator mode", 0))
		return 0;
	if (waveform != TIEPIE_HW_ST_SINE || mode != TIEPIE_HW_GM_CONTINUOUS) {
		fprintf(stderr, "Generator is not configured for a continuous sine wave\n");
		return 0;
	}
	frequency = tiepie_hw_generator_get_frequency(generator);
	if (!check_status("read generator frequency", 0))
		return 0;
	amplitude = tiepie_hw_generator_get_amplitude(generator);
	if (!check_status("read generator amplitude", 0))
		return 0;
	offset = tiepie_hw_generator_get_offset(generator);
	if (!check_status("read generator offset", 0))
		return 0;
	if (!isfinite(frequency) || frequency < 990 || frequency > 1010 ||
			!isfinite(amplitude) || amplitude < 0.49 || amplitude > 0.51 ||
			!isfinite(offset) || fabs(offset) > 0.01) {
		fprintf(stderr, "Generator settings are outside the allowed test limits\n");
		return 0;
	}
	fprintf(stderr, "Generator: sine %.17g Hz, amplitude %.17g V (%.17g Vpp),"
		" offset %.17g V\n", frequency, amplitude, 2 * amplitude, offset);
	if (interrupted) {
		fprintf(stderr, "Interrupted before enabling generator\n");
		return 0;
	}
	tiepie_hw_bool enabled =
		tiepie_hw_generator_set_output_enable(generator, TIEPIE_HW_BOOL_TRUE);
	if (!check_status("enable generator output", 0))
		return 0;
	if (!enabled) {
		fprintf(stderr, "Generator output was not enabled\n");
		return 0;
	}
	if (interrupted) {
		fprintf(stderr, "Interrupted before starting generator\n");
		return 0;
	}
	*start_attempted = 1;
	tiepie_hw_bool started = tiepie_hw_generator_start(generator);
	if (!check_status("start generator", 0))
		return 0;
	if (!started) {
		fprintf(stderr, "Generator did not start\n");
		return 0;
	}
	return 1;
}

static int shutdown_generator(tiepie_hw_handle generator, int *start_attempted)
{
	int ok = 1;

	if (!disable_generator_output(generator)) {
		fprintf(stderr, "WARNING: could not confirm generator output is disabled\n");
		ok = 0;
	}
	if (*start_attempted) {
		tiepie_hw_bool stopped = tiepie_hw_generator_stop(generator);
		if (!check_status("stop generator", 0))
			ok = 0;
		else if (!stopped) {
			fprintf(stderr, "Generator did not stop\n");
			ok = 0;
		} else {
			*start_attempted = 0;
		}
	}
	return ok;
}

static int capture(tiepie_hw_handle scope, tiepie_hw_handle generator, int *start_attempted,
		double requested_rate, int mark_start)
{
	float *data[2] = { NULL, NULL };
	uint64_t length, samples;
	double rate, timeout, ranges[2];
	struct timespec start, now, delay = { 0, 10000000 };
	int running = 0, result = EXIT_FAILURE;

	if (tiepie_hw_oscilloscope_get_channel_count(scope) != 2) {
		if (check_status("read channel count", 0))
			fprintf(stderr, "Expected exactly two channels\n");
		goto cleanup;
	}
	if (!check_status("read channel count", 0))
		goto cleanup;
	if (!(tiepie_hw_oscilloscope_get_measure_modes(scope) & TIEPIE_HW_MM_BLOCK)) {
		if (check_status("read measurement modes", 0))
			fprintf(stderr, "Block mode is unavailable\n");
		goto cleanup;
	}
	if (!check_status("read measurement modes", 0))
		goto cleanup;

	tiepie_hw_oscilloscope_set_measure_mode(scope, TIEPIE_HW_MM_BLOCK);
	if (!check_status("set block mode", 0))
		goto cleanup;
	for (uint16_t ch = 0; ch < 2; ch++) {
		tiepie_hw_oscilloscope_channel_set_enabled(scope, ch, TIEPIE_HW_BOOL_TRUE);
		if (!check_status("enable channel", 0))
			goto cleanup;
		tiepie_hw_oscilloscope_channel_set_coupling(scope, ch, TIEPIE_HW_CK_DCV);
		if (!check_status("set DC coupling", 0))
			goto cleanup;
		tiepie_hw_oscilloscope_channel_set_range(scope, ch, 8.0);
		if (!check_status("set channel range", 1))
			goto cleanup;
	}
	tiepie_hw_oscilloscope_set_sample_rate(scope, requested_rate);
	if (!check_status("set sample rate", 1))
		goto cleanup;
	tiepie_hw_oscilloscope_set_record_length(scope, 10000);
	if (!check_status("set record length", 1))
		goto cleanup;
	if (tiepie_hw_oscilloscope_set_pre_sample_ratio(scope, 0) != 0) {
		if (check_status("set pre-sample ratio", 1))
			fprintf(stderr, "A zero pre-sample ratio is required\n");
		goto cleanup;
	}
	if (!check_status("set pre-sample ratio", 1))
		goto cleanup;
	tiepie_hw_oscilloscope_trigger_set_timeout(scope, 0.1);
	if (!check_status("set trigger timeout", 1))
		goto cleanup;
	if (tiepie_hw_oscilloscope_get_pre_sample_ratio(scope) != 0) {
		if (check_status("read pre-sample ratio", 0))
			fprintf(stderr, "A zero pre-sample ratio is required\n");
		goto cleanup;
	}
	if (!check_status("read pre-sample ratio", 0))
		goto cleanup;
	timeout = tiepie_hw_oscilloscope_trigger_get_timeout(scope);
	if (!check_status("read trigger timeout", 0))
		goto cleanup;
	if (!isfinite(timeout) || timeout < 0) {
		fprintf(stderr, "A finite trigger timeout is required\n");
		goto cleanup;
	}

	rate = tiepie_hw_oscilloscope_get_sample_rate(scope);
	if (!check_status("read sample rate", 0))
		goto cleanup;
	if (!isfinite(rate) || rate <= 0) {
		fprintf(stderr, "Invalid sample rate\n");
		goto cleanup;
	}
	length = tiepie_hw_oscilloscope_get_record_length(scope);
	if (!check_status("read record length", 0))
		goto cleanup;
	if (length == 0 || length > 1000000 || length > SIZE_MAX / sizeof(float)) {
		fprintf(stderr, "Invalid record length: %" PRIu64 "\n", length);
		goto cleanup;
	}
	for (uint16_t ch = 0; ch < 2; ch++) {
		tiepie_hw_bool enabled = tiepie_hw_oscilloscope_channel_get_enabled(scope, ch);
		if (!check_status("read channel enabled", 0))
			goto cleanup;
		if (!enabled) {
			fprintf(stderr, "Channel %u is not enabled\n", (unsigned)ch + 1);
			goto cleanup;
		}
		uint64_t coupling = tiepie_hw_oscilloscope_channel_get_coupling(scope, ch);
		if (!check_status("read channel coupling", 0))
			goto cleanup;
		if (coupling != TIEPIE_HW_CK_DCV) {
			fprintf(stderr, "Channel %u is not DC coupled\n", (unsigned)ch + 1);
			goto cleanup;
		}
		ranges[ch] = tiepie_hw_oscilloscope_channel_get_range(scope, ch);
		if (!check_status("read channel range", 0))
			goto cleanup;
		if (!isfinite(ranges[ch]) || ranges[ch] <= 0) {
			fprintf(stderr, "Invalid channel range\n");
			goto cleanup;
		}
		data[ch] = malloc((size_t)length * sizeof(*data[ch]));
		if (!data[ch]) {
			fprintf(stderr, "Cannot allocate sample buffer\n");
			goto cleanup;
		}
	}
	fprintf(stderr, "Sample rate: %.17g Hz; record length: %" PRIu64
		"; ranges: %.17g V, %.17g V; trigger timeout: %.17g s\n",
		rate, length, ranges[0], ranges[1], timeout);
	if (mark_start && fprintf(stderr, "Requested sample rate: %.17g Hz\n", requested_rate) < 0)
		goto output_error;
	if (clock_gettime(CLOCK_MONOTONIC, &start) != 0) {
		perror("clock_gettime");
		goto cleanup;
	}
	if (mark_start && !hs5_marker("begin"))
		goto cleanup;
	tiepie_hw_bool started = tiepie_hw_oscilloscope_start(scope);
	running = started;
	if (mark_start && !hs5_marker("end"))
		goto cleanup;
	if (!started) {
		if (check_status("start acquisition", 0))
			fprintf(stderr, "Acquisition did not start\n");
		goto cleanup;
	}
	if (!check_status("start acquisition", 0))
		goto cleanup;
	for (;;) {
		if (interrupted) {
			fprintf(stderr, "Acquisition interrupted\n");
			goto cleanup;
		}
		tiepie_hw_bool ready = tiepie_hw_oscilloscope_is_data_ready(scope);
		if (!check_status("check acquisition", 0))
			goto cleanup;
		if (interrupted) {
			fprintf(stderr, "Acquisition interrupted\n");
			goto cleanup;
		}
		if (ready) {
			running = 0;
			break;
		}
		if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
			perror("clock_gettime");
			goto cleanup;
		}
		if (now.tv_sec - start.tv_sec >= 10) {
			fprintf(stderr, "Acquisition timed out after approximately 10 seconds\n");
			goto cleanup;
		}
		if (nanosleep(&delay, NULL) != 0 && errno != EINTR) {
			perror("nanosleep");
			goto cleanup;
		}
	}
	samples = tiepie_hw_oscilloscope_get_data(scope, data, 2, 0, length);
	if (!check_status("read samples", 0))
		goto cleanup;
	if (samples != length) {
		fprintf(stderr, "Incomplete capture: %" PRIu64 " of %" PRIu64 " samples\n",
			samples, length);
		goto cleanup;
	}
	if (generator != TIEPIE_HW_HANDLE_INVALID &&
			!shutdown_generator(generator, start_attempted))
		goto cleanup;
	if (interrupted) {
		fprintf(stderr, "Capture interrupted\n");
		goto cleanup;
	}
	if (printf("sample,ch1_volts,ch2_volts\n") < 0)
		goto output_error;
	for (uint64_t i = 0; i < samples; i++) {
		if (interrupted) {
			fprintf(stderr, "Capture output interrupted\n");
			goto cleanup;
		}
		if (printf("%" PRIu64 ",%.9g,%.9g\n", i,
				(double)data[0][i], (double)data[1][i]) < 0)
			goto output_error;
	}
	if (fflush(stdout) != 0)
		goto output_error;
	result = EXIT_SUCCESS;
	goto cleanup;

output_error:
	perror("write capture");
cleanup:
	if (running) {
		tiepie_hw_oscilloscope_stop(scope);
		if (!check_status("stop acquisition", 0))
			result = EXIT_FAILURE;
	}
	free(data[0]);
	free(data[1]);
	return result;
}

int main(int argc, char **argv)
{
	tiepie_hw_handle scope = TIEPIE_HW_HANDLE_INVALID;
	tiepie_hw_handle generator = TIEPIE_HW_HANDLE_INVALID;
	uint32_t count, serial;
	char *end;
	unsigned long parsed;
	int result = EXIT_FAILURE, use_generator = 0, start_attempted = 0;
	int mark_start = 0, rate_set = 0;
	double requested_rate = 1000000.0;

	if (argc < 2 ||
			argv[1][0] < '0' || argv[1][0] > '9') {
		fprintf(stderr, "Usage: %s SERIAL_NUMBER [--awg] [--sample-rate HZ] [--mark-start] > capture.csv\n", argv[0]);
		return EXIT_FAILURE;
	}
	errno = 0;
	parsed = strtoul(argv[1], &end, 10);
	if (errno || *end || parsed > UINT32_MAX) {
		fprintf(stderr, "Invalid serial number\n");
		return EXIT_FAILURE;
	}
	serial = (uint32_t)parsed;
	for (int i = 2; i < argc; i++) {
		if (strcmp(argv[i], "--awg") == 0 && !use_generator)
			use_generator = 1;
		else if (strcmp(argv[i], "--mark-start") == 0 && !mark_start)
			mark_start = 1;
		else if (strcmp(argv[i], "--sample-rate") == 0 && !rate_set && i + 1 < argc) {
			errno = 0;
			requested_rate = strtod(argv[++i], &end);
			if (errno || end == argv[i] || *end || !isfinite(requested_rate) || requested_rate <= 0) {
				fprintf(stderr, "Sample rate must be finite and positive\n");
				return EXIT_FAILURE;
			}
			rate_set = 1;
		} else {
			fprintf(stderr, "Invalid or duplicate option: %s\n", argv[i]);
			return EXIT_FAILURE;
		}
	}
	if (use_generator && !install_signal_handlers())
		return EXIT_FAILURE;
	tiepie_hw_init();
	if (!tiepie_hw_is_initialized()) {
		fprintf(stderr, "Cannot initialize SDK\n");
		return EXIT_FAILURE;
	}
	tiepie_hw_devicelist_update();
	if (!check_status("update device list", 0))
		goto cleanup;
	count = tiepie_hw_devicelist_get_count();
	if (!check_status("read device count", 0))
		goto cleanup;
	for (uint32_t i = 0; i < count; i++) {
		tiepie_hw_handle item = tiepie_hw_devicelist_get_item_by_index(i);
		uint32_t found;
		int ok;

		if (!check_status("get device-list item", 0))
			goto cleanup;
		if (item == TIEPIE_HW_HANDLE_INVALID) {
			fprintf(stderr, "Invalid device-list item\n");
			goto cleanup;
		}
		found = tiepie_hw_devicelistitem_get_serial_number(item);
		ok = check_status("read serial number", 0);
		if (ok && found == serial) {
			if (use_generator) {
				tiepie_hw_productid product = tiepie_hw_devicelistitem_get_product_id(item);
				ok = check_status("read product ID", 0);
				if (ok && product != TIEPIE_HW_PRODUCTID_HS5) {
					fprintf(stderr, "Selected device is not an HS5\n");
					ok = 0;
				}
			}
			if (ok) {
				scope = tiepie_hw_devicelistitem_open_oscilloscope(item);
				ok = check_status("open oscilloscope", 0);
			}
			if (ok && scope == TIEPIE_HW_HANDLE_INVALID) {
				fprintf(stderr, "Invalid oscilloscope handle\n");
				ok = 0;
			}
			if (ok && use_generator) {
				generator = tiepie_hw_devicelistitem_open_generator(item);
				ok = check_status("open generator", 0);
				if (ok && generator == TIEPIE_HW_HANDLE_INVALID) {
					fprintf(stderr, "Invalid generator handle\n");
					ok = 0;
				}
			}
		}
		tiepie_hw_object_close(item);
		if (!check_status("close device-list item", 0) || !ok)
			goto cleanup;
		if (scope != TIEPIE_HW_HANDLE_INVALID)
			break;
	}
	if (scope == TIEPIE_HW_HANDLE_INVALID) {
		fprintf(stderr, "No device found with the requested serial number\n");
		goto cleanup;
	}
	if (use_generator && !start_generator(generator, &start_attempted))
		goto cleanup;
	if (interrupted) {
		fprintf(stderr, "Interrupted before acquisition\n");
		goto cleanup;
	}
	result = capture(scope, generator, &start_attempted, requested_rate, mark_start);
cleanup:
	if (generator != TIEPIE_HW_HANDLE_INVALID) {
		if (!shutdown_generator(generator, &start_attempted))
			result = EXIT_FAILURE;
		tiepie_hw_object_close(generator);
		if (!check_status("close generator", 0))
			result = EXIT_FAILURE;
	}
	if (scope != TIEPIE_HW_HANDLE_INVALID) {
		tiepie_hw_object_close(scope);
		if (!check_status("close oscilloscope", 0))
			result = EXIT_FAILURE;
	}
	tiepie_hw_fini();
	if (interrupted)
		result = EXIT_FAILURE;
	return result;
}
