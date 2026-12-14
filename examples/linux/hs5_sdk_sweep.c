/*
 * One HS5 block acquisition through TiePie's Linux SDK, with every setting
 * given as key=value. Used to record SDK sessions that differ in exactly
 * one setting, so the USB protocol for that setting can be decoded.
 *
 *   hs5-sdk-sweep info                 print capabilities and exit
 *   hs5-sdk-sweep [key=value ...] > capture.csv 2> capture.log
 *
 * Oscilloscope keys (defaults in brackets):
 *   rate=HZ [1e6]  length=N [10000]  pre=0..1 [0]  res=BITS [device default]
 *   range1=V range2=V [8]  cpl1=dc|ac cpl2=dc|ac [dc]  en2=0|1 [1]
 *   timeout=S [0.1, -1 = wait for trigger]
 *   trig=none|ch1|ch2 [none]  kind=rising|falling|any [rising]
 *   level=0..1 [0.5]  hyst=0..1 [SDK default]
 * Generator keys (output is enabled only with awg=1):
 *   awg=0|1 [0]  wave=sine|square|triangle|dc|noise [sine]  freq=HZ [1000]
 *   amp=V [0.5]  offset=V [0]  sym=0..1 [SDK default]
 *
 * The first HS5 in the device list is used. The serial number is never
 * printed. Requested and SDK-reported values are written to stderr.
 */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <inttypes.h>
#include <libtiepie-hw.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct settings {
	double rate, pre, range[2], timeout, level, hyst;
	uint64_t length;
	int res, en2, trig, awg;
	uint64_t cpl[2], kind;
	uint32_t wave;
	double freq, amp, offset, sym;
};

static int failed(const char *what)
{
	tiepie_hw_status st = tiepie_hw_get_last_status();

	if (st == TIEPIE_HW_STATUS_SUCCESS ||
			st == TIEPIE_HW_STATUS_VALUE_MODIFIED ||
			st == TIEPIE_HW_STATUS_VALUE_CLIPPED)
		return 0;
	fprintf(stderr, "%s failed (TiePie status %d)\n", what, (int)st);
	return 1;
}

static int parse_double(const char *s, double *out)
{
	char *end;

	errno = 0;
	*out = strtod(s, &end);
	return !errno && end != s && !*end && isfinite(*out);
}

static int parse_option(struct settings *s, const char *arg)
{
	const char *eq = strchr(arg, '=');
	char key[16];
	const char *v;
	double d;
	size_t n;

	if (!eq || (n = (size_t)(eq - arg)) >= sizeof(key))
		return 0;
	memcpy(key, arg, n);
	key[n] = '\0';
	v = eq + 1;

#define IS(k) (strcmp(key, k) == 0)
	if (IS("cpl1") || IS("cpl2")) {
		uint64_t c = strcmp(v, "ac") == 0 ? TIEPIE_HW_CK_ACV :
			strcmp(v, "dc") == 0 ? TIEPIE_HW_CK_DCV : 0;
		if (!c)
			return 0;
		s->cpl[key[3] - '1'] = c;
		return 1;
	}
	if (IS("trig")) {
		s->trig = strcmp(v, "ch1") == 0 ? 1 : strcmp(v, "ch2") == 0 ? 2 :
			strcmp(v, "none") == 0 ? 0 : -1;
		return s->trig >= 0;
	}
	if (IS("kind")) {
		s->kind = strcmp(v, "rising") == 0 ? TIEPIE_HW_TK_RISINGEDGE :
			strcmp(v, "falling") == 0 ? TIEPIE_HW_TK_FALLINGEDGE :
			strcmp(v, "any") == 0 ? TIEPIE_HW_TK_ANYEDGE : 0;
		return s->kind != 0;
	}
	if (IS("wave")) {
		s->wave = strcmp(v, "sine") == 0 ? TIEPIE_HW_ST_SINE :
			strcmp(v, "square") == 0 ? TIEPIE_HW_ST_SQUARE :
			strcmp(v, "triangle") == 0 ? TIEPIE_HW_ST_TRIANGLE :
			strcmp(v, "dc") == 0 ? TIEPIE_HW_ST_DC :
			strcmp(v, "noise") == 0 ? TIEPIE_HW_ST_NOISE : 0;
		return s->wave != 0;
	}
	if (!parse_double(v, &d))
		return 0;
	if (IS("rate")) s->rate = d;
	else if (IS("length")) s->length = (uint64_t)d;
	else if (IS("pre")) s->pre = d;
	else if (IS("res")) s->res = (int)d;
	else if (IS("range1")) s->range[0] = d;
	else if (IS("range2")) s->range[1] = d;
	else if (IS("en2")) s->en2 = d != 0;
	else if (IS("timeout")) s->timeout = d;
	else if (IS("level")) s->level = d;
	else if (IS("hyst")) s->hyst = d;
	else if (IS("awg")) s->awg = d != 0;
	else if (IS("freq")) s->freq = d;
	else if (IS("amp")) s->amp = d;
	else if (IS("offset")) s->offset = d;
	else if (IS("sym")) s->sym = d;
	else return 0;
#undef IS
	return 1;
}

static void print_info(tiepie_hw_handle scope, tiepie_hw_handle gen)
{
	double ranges[32];
	uint8_t res[16];
	uint32_t n, i;

	n = tiepie_hw_oscilloscope_channel_get_ranges(scope, 0, ranges, 32);
	fprintf(stderr, "CH1 ranges:");
	for (i = 0; i < n && i < 32; i++)
		fprintf(stderr, " %g", ranges[i]);
	n = tiepie_hw_oscilloscope_get_resolutions(scope, res, 16);
	fprintf(stderr, "\nResolutions:");
	for (i = 0; i < n && i < 16; i++)
		fprintf(stderr, " %u", res[i]);
	fprintf(stderr, "\nResolution: %u\nMax sample rate: %g\n"
		"Max record length: %" PRIu64 "\n",
		tiepie_hw_oscilloscope_get_resolution(scope),
		tiepie_hw_oscilloscope_get_sample_rate_max(scope),
		tiepie_hw_oscilloscope_get_record_length_max(scope));
	if (gen != TIEPIE_HW_HANDLE_INVALID) {
		n = tiepie_hw_generator_get_amplitude_ranges(gen, ranges, 32);
		fprintf(stderr, "Generator amplitude ranges:");
		for (i = 0; i < n && i < 32; i++)
			fprintf(stderr, " %g", ranges[i]);
		fprintf(stderr, "\nGenerator amplitude max: %g, offset %g..%g, "
			"frequency max %g\n",
			tiepie_hw_generator_get_amplitude_max(gen),
			tiepie_hw_generator_get_offset_min(gen),
			tiepie_hw_generator_get_offset_max(gen),
			tiepie_hw_generator_get_frequency_max(gen));
	}
}

static int configure_generator(tiepie_hw_handle gen, const struct settings *s)
{
	tiepie_hw_generator_set_signal_type(gen, s->wave);
	if (failed("generator signal type")) return 0;
	if (s->wave != TIEPIE_HW_ST_DC) {
		if (s->wave != TIEPIE_HW_ST_NOISE) {
			tiepie_hw_generator_set_mode(gen, TIEPIE_HW_GM_CONTINUOUS);
			if (failed("generator mode")) return 0;
		}
		tiepie_hw_generator_set_frequency(gen, s->freq);
		if (failed("generator frequency")) return 0;
		tiepie_hw_generator_set_amplitude(gen, s->amp);
		if (failed("generator amplitude")) return 0;
	}
	tiepie_hw_generator_set_offset(gen, s->offset);
	if (failed("generator offset")) return 0;
	if (!isnan(s->sym)) {
		tiepie_hw_generator_set_symmetry(gen, s->sym);
		if (failed("generator symmetry")) return 0;
	}
	fprintf(stderr, "Generator: type %" PRIu32 ", %.17g Hz, amplitude %.17g V, "
		"offset %.17g V, symmetry %.17g\n",
		tiepie_hw_generator_get_signal_type(gen),
		s->wave == TIEPIE_HW_ST_DC ? 0.0 : tiepie_hw_generator_get_frequency(gen),
		s->wave == TIEPIE_HW_ST_DC ? 0.0 : tiepie_hw_generator_get_amplitude(gen),
		tiepie_hw_generator_get_offset(gen),
		s->wave == TIEPIE_HW_ST_SQUARE || s->wave == TIEPIE_HW_ST_TRIANGLE ?
			tiepie_hw_generator_get_symmetry(gen) : NAN);
	tiepie_hw_generator_set_output_enable(gen, TIEPIE_HW_BOOL_TRUE);
	if (failed("generator output enable")) return 0;
	tiepie_hw_generator_start(gen);
	return !failed("generator start");
}

static int configure_scope(tiepie_hw_handle scope, const struct settings *s)
{
	tiepie_hw_oscilloscope_set_measure_mode(scope, TIEPIE_HW_MM_BLOCK);
	if (failed("block mode")) return 0;
	if (s->res) {
		tiepie_hw_oscilloscope_set_resolution(scope, (uint8_t)s->res);
		if (failed("resolution")) return 0;
	}
	for (uint16_t ch = 0; ch < 2; ch++) {
		tiepie_hw_oscilloscope_channel_set_enabled(scope, ch,
			ch == 0 || s->en2 ? TIEPIE_HW_BOOL_TRUE : TIEPIE_HW_BOOL_FALSE);
		if (failed("channel enable")) return 0;
		tiepie_hw_oscilloscope_channel_set_coupling(scope, ch, s->cpl[ch]);
		if (failed("coupling")) return 0;
		tiepie_hw_oscilloscope_channel_set_range(scope, ch, s->range[ch]);
		if (failed("range")) return 0;
		tiepie_hw_oscilloscope_channel_trigger_set_enabled(scope, ch,
			s->trig == ch + 1 ? TIEPIE_HW_BOOL_TRUE : TIEPIE_HW_BOOL_FALSE);
		if (failed("trigger enable")) return 0;
	}
	tiepie_hw_oscilloscope_set_sample_rate(scope, s->rate);
	if (failed("sample rate")) return 0;
	tiepie_hw_oscilloscope_set_record_length(scope, s->length);
	if (failed("record length")) return 0;
	tiepie_hw_oscilloscope_set_pre_sample_ratio(scope, s->pre);
	if (failed("pre-sample ratio")) return 0;
	if (s->trig) {
		uint16_t ch = (uint16_t)(s->trig - 1);

		tiepie_hw_oscilloscope_channel_trigger_set_kind(scope, ch, s->kind);
		if (failed("trigger kind")) return 0;
		tiepie_hw_oscilloscope_channel_trigger_set_level(scope, ch, 0, s->level);
		if (failed("trigger level")) return 0;
		if (!isnan(s->hyst)) {
			tiepie_hw_oscilloscope_channel_trigger_set_hysteresis(scope, ch, 0, s->hyst);
			if (failed("trigger hysteresis")) return 0;
		}
	}
	tiepie_hw_oscilloscope_trigger_set_timeout(scope,
		s->timeout < 0 ? TIEPIE_HW_TO_INFINITY : s->timeout);
	if (failed("trigger timeout")) return 0;

	fprintf(stderr, "Scope: rate %.17g Hz, length %" PRIu64 ", pre %.17g, "
		"resolution %u, ranges %.17g/%.17g V, coupling %" PRIu64 "/%" PRIu64
		", CH2 %s, timeout %.17g s\n",
		tiepie_hw_oscilloscope_get_sample_rate(scope),
		tiepie_hw_oscilloscope_get_record_length(scope),
		tiepie_hw_oscilloscope_get_pre_sample_ratio(scope),
		tiepie_hw_oscilloscope_get_resolution(scope),
		tiepie_hw_oscilloscope_channel_get_range(scope, 0),
		tiepie_hw_oscilloscope_channel_get_range(scope, 1),
		tiepie_hw_oscilloscope_channel_get_coupling(scope, 0),
		tiepie_hw_oscilloscope_channel_get_coupling(scope, 1),
		s->en2 ? "on" : "off",
		tiepie_hw_oscilloscope_trigger_get_timeout(scope));
	if (s->trig) {
		uint16_t ch = (uint16_t)(s->trig - 1);

		fprintf(stderr, "Trigger: CH%d kind %" PRIu64 ", level %.17g, "
			"hysteresis %.17g\n", s->trig,
			tiepie_hw_oscilloscope_channel_trigger_get_kind(scope, ch),
			tiepie_hw_oscilloscope_channel_trigger_get_level(scope, ch, 0),
			tiepie_hw_oscilloscope_channel_trigger_get_hysteresis(scope, ch, 0));
	}
	return 1;
}

static int acquire(tiepie_hw_handle scope, const struct settings *s)
{
	uint64_t length = tiepie_hw_oscilloscope_get_record_length(scope);
	float *data[2] = { NULL, NULL };
	struct timespec t0, now, delay = { 0, 5000000 };
	int ok = 0;

	if (length == 0 || length > 100000000)
		return 0;
	data[0] = malloc(length * sizeof(float));
	data[1] = s->en2 ? malloc(length * sizeof(float)) : NULL;
	if (!data[0] || (s->en2 && !data[1]))
		goto out;
	clock_gettime(CLOCK_MONOTONIC, &t0);
	tiepie_hw_oscilloscope_start(scope);
	if (failed("start"))
		goto out;
	while (!tiepie_hw_oscilloscope_is_data_ready(scope)) {
		clock_gettime(CLOCK_MONOTONIC, &now);
		if (now.tv_sec - t0.tv_sec > 20) {
			fprintf(stderr, "Timeout\n");
			tiepie_hw_oscilloscope_stop(scope);
			goto out;
		}
		nanosleep(&delay, NULL);
	}
	if (tiepie_hw_oscilloscope_get_data(scope, data, s->en2 ? 2 : 1, 0,
			length) != length || failed("get data"))
		goto out;
	fprintf(stderr, "Triggered: %s\n",
		tiepie_hw_oscilloscope_is_timeout_triggered(scope) ? "timeout" : "event");
	printf("sample,ch1_volts%s\n", s->en2 ? ",ch2_volts" : "");
	for (uint64_t i = 0; i < length; i++) {
		if (s->en2)
			printf("%" PRIu64 ",%.9g,%.9g\n", i, (double)data[0][i],
				(double)data[1][i]);
		else
			printf("%" PRIu64 ",%.9g\n", i, (double)data[0][i]);
	}
	ok = 1;
out:
	free(data[0]);
	free(data[1]);
	return ok;
}

int main(int argc, char **argv)
{
	struct settings s = {
		.rate = 1e6, .pre = 0, .range = { 8, 8 }, .timeout = 0.1,
		.level = 0.5, .hyst = NAN, .length = 10000, .en2 = 1,
		.cpl = { TIEPIE_HW_CK_DCV, TIEPIE_HW_CK_DCV },
		.kind = TIEPIE_HW_TK_RISINGEDGE, .wave = TIEPIE_HW_ST_SINE,
		.freq = 1000, .amp = 0.5, .offset = 0, .sym = NAN,
	};
	tiepie_hw_handle scope = TIEPIE_HW_HANDLE_INVALID;
	tiepie_hw_handle gen = TIEPIE_HW_HANDLE_INVALID;
	int info = argc == 2 && strcmp(argv[1], "info") == 0;
	int result = EXIT_FAILURE;

	for (int i = 1; i < argc && !info; i++) {
		if (!parse_option(&s, argv[i])) {
			fprintf(stderr, "Invalid option: %s\n", argv[i]);
			return EXIT_FAILURE;
		}
	}
	tiepie_hw_init();
	tiepie_hw_devicelist_update();
	for (uint32_t i = 0; i < tiepie_hw_devicelist_get_count(); i++) {
		tiepie_hw_handle item = tiepie_hw_devicelist_get_item_by_index(i);

		if (tiepie_hw_devicelistitem_get_product_id(item) == TIEPIE_HW_PRODUCTID_HS5) {
			scope = tiepie_hw_devicelistitem_open_oscilloscope(item);
			if (info || s.awg)
				gen = tiepie_hw_devicelistitem_open_generator(item);
		}
		tiepie_hw_object_close(item);
		if (scope != TIEPIE_HW_HANDLE_INVALID)
			break;
	}
	if (scope == TIEPIE_HW_HANDLE_INVALID) {
		fprintf(stderr, "No HS5 found\n");
		goto out;
	}
	if (info) {
		print_info(scope, gen);
		result = EXIT_SUCCESS;
		goto out;
	}
	if (s.awg && (gen == TIEPIE_HW_HANDLE_INVALID || !configure_generator(gen, &s)))
		goto out;
	if (configure_scope(scope, &s) && acquire(scope, &s))
		result = EXIT_SUCCESS;
out:
	if (gen != TIEPIE_HW_HANDLE_INVALID) {
		tiepie_hw_generator_set_output_enable(gen, TIEPIE_HW_BOOL_FALSE);
		tiepie_hw_generator_stop(gen);
		tiepie_hw_object_close(gen);
	}
	if (scope != TIEPIE_HW_HANDLE_INVALID)
		tiepie_hw_object_close(scope);
	tiepie_hw_fini();
	return result;
}
