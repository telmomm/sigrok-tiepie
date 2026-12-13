#include <inttypes.h>
#include <libtiepie-hw.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static tiepie_hw_status status;
static int output_enabled;
static double sample_rate;

static int scenario(const char *name)
{
	const char *value = getenv("MOCK_SCENARIO");
	return value && strcmp(value, name) == 0;
}

tiepie_hw_status tiepie_hw_get_last_status(void) { return status; }
void tiepie_hw_init(void) { }
tiepie_hw_bool tiepie_hw_is_initialized(void)
{ return scenario("init-error") ? TIEPIE_HW_BOOL_FALSE : TIEPIE_HW_BOOL_TRUE; }
void tiepie_hw_fini(void) { fprintf(stderr, "mock: finalized\n"); }
void tiepie_hw_devicelist_update(void) { status = TIEPIE_HW_STATUS_SUCCESS; }
uint32_t tiepie_hw_devicelist_get_count(void) { status = TIEPIE_HW_STATUS_SUCCESS; return 1; }
tiepie_hw_handle tiepie_hw_devicelist_get_item_by_index(uint32_t index)
{ (void)index; status = TIEPIE_HW_STATUS_SUCCESS; return 1; }
uint32_t tiepie_hw_devicelistitem_get_serial_number(tiepie_hw_handle item)
{ (void)item; status = TIEPIE_HW_STATUS_SUCCESS; return 123; }
tiepie_hw_productid tiepie_hw_devicelistitem_get_product_id(tiepie_hw_handle item)
{ (void)item; status = TIEPIE_HW_STATUS_SUCCESS; return scenario("other-product") ? TIEPIE_HW_PRODUCTID_HS3 : TIEPIE_HW_PRODUCTID_HS5; }
tiepie_hw_handle tiepie_hw_devicelistitem_open_oscilloscope(tiepie_hw_handle item)
{ (void)item; status = TIEPIE_HW_STATUS_SUCCESS; return 2; }
tiepie_hw_handle tiepie_hw_devicelistitem_open_generator(tiepie_hw_handle item)
{ (void)item; status = TIEPIE_HW_STATUS_SUCCESS; fprintf(stderr, "mock: generator opened\n"); return 3; }
void tiepie_hw_object_close(tiepie_hw_handle handle)
{ status = TIEPIE_HW_STATUS_SUCCESS; fprintf(stderr, "mock: closed %" PRIu32 "\n", handle); }
tiepie_hw_bool tiepie_hw_generator_set_output_enable(tiepie_hw_handle gen, tiepie_hw_bool value)
{
	(void)gen;
	if (!value && output_enabled && scenario("disable-error")) {
		status = TIEPIE_HW_STATUS_UNSUCCESSFUL;
		fprintf(stderr, "mock: disable failed\n");
		return TIEPIE_HW_BOOL_TRUE;
	}
	output_enabled = value;
	fprintf(stderr, "mock: output %s\n", value ? "on" : "off");
	status = value && scenario("enable-error") ? TIEPIE_HW_STATUS_UNSUCCESSFUL : TIEPIE_HW_STATUS_SUCCESS;
	return value;
}
tiepie_hw_bool tiepie_hw_generator_is_running(tiepie_hw_handle gen)
{ (void)gen; status = TIEPIE_HW_STATUS_SUCCESS; return TIEPIE_HW_BOOL_FALSE; }
tiepie_hw_bool tiepie_hw_generator_stop(tiepie_hw_handle gen)
{ (void)gen; status = TIEPIE_HW_STATUS_SUCCESS; fprintf(stderr, "mock: generator stopped\n"); return TIEPIE_HW_BOOL_TRUE; }
uint32_t tiepie_hw_generator_set_signal_type(tiepie_hw_handle gen, uint32_t value)
{ (void)gen; status = TIEPIE_HW_STATUS_SUCCESS; return value; }
uint64_t tiepie_hw_generator_set_mode(tiepie_hw_handle gen, uint64_t value)
{ (void)gen; status = TIEPIE_HW_STATUS_SUCCESS; return value; }
uint32_t tiepie_hw_generator_get_signal_type(tiepie_hw_handle gen)
{ (void)gen; status = TIEPIE_HW_STATUS_SUCCESS; return TIEPIE_HW_ST_SINE; }
uint64_t tiepie_hw_generator_get_mode(tiepie_hw_handle gen)
{ (void)gen; status = TIEPIE_HW_STATUS_SUCCESS; return TIEPIE_HW_GM_CONTINUOUS; }
double tiepie_hw_generator_set_frequency(tiepie_hw_handle gen, double value)
{ (void)gen; status = TIEPIE_HW_STATUS_SUCCESS; return value; }
double tiepie_hw_generator_set_offset(tiepie_hw_handle gen, double value)
{ (void)gen; status = TIEPIE_HW_STATUS_SUCCESS; return value; }
double tiepie_hw_generator_set_amplitude(tiepie_hw_handle gen, double value)
{ (void)gen; status = TIEPIE_HW_STATUS_SUCCESS; return value; }
double tiepie_hw_generator_get_frequency(tiepie_hw_handle gen)
{ (void)gen; status = TIEPIE_HW_STATUS_SUCCESS; return 1000; }
double tiepie_hw_generator_get_offset(tiepie_hw_handle gen)
{ (void)gen; status = TIEPIE_HW_STATUS_SUCCESS; return 0; }
double tiepie_hw_generator_get_amplitude(tiepie_hw_handle gen)
{ (void)gen; status = TIEPIE_HW_STATUS_SUCCESS; return scenario("unsafe-amplitude") ? 2 : 0.5; }
tiepie_hw_bool tiepie_hw_generator_start(tiepie_hw_handle gen)
{
	(void)gen;
	status = scenario("start-error") ? TIEPIE_HW_STATUS_UNSUCCESSFUL : TIEPIE_HW_STATUS_SUCCESS;
	fprintf(stderr, "mock: generator start\n");
	return scenario("start-error") ? TIEPIE_HW_BOOL_FALSE : TIEPIE_HW_BOOL_TRUE;
}
uint16_t tiepie_hw_oscilloscope_get_channel_count(tiepie_hw_handle scope)
{ (void)scope; status = TIEPIE_HW_STATUS_SUCCESS; return 2; }
uint32_t tiepie_hw_oscilloscope_get_measure_modes(tiepie_hw_handle scope)
{ (void)scope; status = TIEPIE_HW_STATUS_SUCCESS; return TIEPIE_HW_MM_BLOCK; }
uint32_t tiepie_hw_oscilloscope_set_measure_mode(tiepie_hw_handle scope, uint32_t mode)
{ (void)scope; status = TIEPIE_HW_STATUS_SUCCESS; return mode; }
tiepie_hw_bool tiepie_hw_oscilloscope_channel_set_enabled(tiepie_hw_handle scope, uint16_t ch, tiepie_hw_bool value)
{ (void)scope; (void)ch; status = TIEPIE_HW_STATUS_SUCCESS; return value; }
uint64_t tiepie_hw_oscilloscope_channel_set_coupling(tiepie_hw_handle scope, uint16_t ch, uint64_t value)
{ (void)scope; (void)ch; status = TIEPIE_HW_STATUS_SUCCESS; return value; }
double tiepie_hw_oscilloscope_channel_set_range(tiepie_hw_handle scope, uint16_t ch, double value)
{ (void)scope; (void)ch; status = TIEPIE_HW_STATUS_SUCCESS; return value; }
double tiepie_hw_oscilloscope_set_sample_rate(tiepie_hw_handle scope, double value)
{ (void)scope; status = TIEPIE_HW_STATUS_VALUE_MODIFIED; sample_rate = value / 2; return sample_rate; }
uint64_t tiepie_hw_oscilloscope_set_record_length(tiepie_hw_handle scope, uint64_t value)
{ (void)scope; (void)value; status = TIEPIE_HW_STATUS_VALUE_MODIFIED; return 3; }
double tiepie_hw_oscilloscope_set_pre_sample_ratio(tiepie_hw_handle scope, double value)
{ (void)scope; status = TIEPIE_HW_STATUS_SUCCESS; return scenario("pre") ? 0.5 : value; }
double tiepie_hw_oscilloscope_get_pre_sample_ratio(tiepie_hw_handle scope)
{ (void)scope; status = TIEPIE_HW_STATUS_SUCCESS; return scenario("pre-final") ? 0.5 : 0; }
double tiepie_hw_oscilloscope_trigger_set_timeout(tiepie_hw_handle scope, double value)
{ (void)scope; status = TIEPIE_HW_STATUS_SUCCESS; return value; }
double tiepie_hw_oscilloscope_trigger_get_timeout(tiepie_hw_handle scope)
{ (void)scope; status = TIEPIE_HW_STATUS_SUCCESS; return scenario("no-timeout") ? -1 : 0.1; }
double tiepie_hw_oscilloscope_get_sample_rate(tiepie_hw_handle scope)
{ (void)scope; status = TIEPIE_HW_STATUS_SUCCESS; return sample_rate; }
uint64_t tiepie_hw_oscilloscope_get_record_length(tiepie_hw_handle scope)
{ (void)scope; status = TIEPIE_HW_STATUS_SUCCESS; return 3; }
tiepie_hw_bool tiepie_hw_oscilloscope_channel_get_enabled(tiepie_hw_handle scope, uint16_t ch)
{ (void)scope; (void)ch; status = TIEPIE_HW_STATUS_SUCCESS; return TIEPIE_HW_BOOL_TRUE; }
uint64_t tiepie_hw_oscilloscope_channel_get_coupling(tiepie_hw_handle scope, uint16_t ch)
{ (void)scope; (void)ch; status = TIEPIE_HW_STATUS_SUCCESS; return TIEPIE_HW_CK_DCV; }
double tiepie_hw_oscilloscope_channel_get_range(tiepie_hw_handle scope, uint16_t ch)
{ (void)scope; (void)ch; status = TIEPIE_HW_STATUS_SUCCESS; return 8; }
tiepie_hw_bool tiepie_hw_oscilloscope_start(tiepie_hw_handle scope)
{
	(void)scope;
	status = scenario("acquisition-start-error") ? TIEPIE_HW_STATUS_UNSUCCESSFUL : TIEPIE_HW_STATUS_SUCCESS;
	fprintf(stderr, "mock: acquisition start\n");
	return scenario("acquisition-start-error") ? TIEPIE_HW_BOOL_FALSE : TIEPIE_HW_BOOL_TRUE;
}
tiepie_hw_bool tiepie_hw_oscilloscope_is_data_ready(tiepie_hw_handle scope)
{
	(void)scope;
	if (scenario("interrupt"))
		raise(SIGINT);
	status = scenario("poll-error") ? TIEPIE_HW_STATUS_UNSUCCESSFUL : TIEPIE_HW_STATUS_SUCCESS;
	return scenario("poll-error") ? TIEPIE_HW_BOOL_FALSE : TIEPIE_HW_BOOL_TRUE;
}
tiepie_hw_bool tiepie_hw_oscilloscope_stop(tiepie_hw_handle scope)
{ (void)scope; status = TIEPIE_HW_STATUS_SUCCESS; fprintf(stderr, "mock: stopped\n"); return TIEPIE_HW_BOOL_TRUE; }
uint64_t tiepie_hw_oscilloscope_get_data(tiepie_hw_handle scope, float **buffers,
	uint16_t channels, uint64_t start, uint64_t count)
{
	(void)scope; (void)channels; (void)start; (void)count;
	status = TIEPIE_HW_STATUS_SUCCESS;
	for (int i = 0; i < 3; i++) {
		buffers[0][i] = (float)i;
		buffers[1][i] = (float)-i;
	}
	return scenario("short") ? 2 : 3;
}
