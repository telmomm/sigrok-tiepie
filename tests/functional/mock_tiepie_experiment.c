#include <libtiepie-hw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static tiepie_hw_status status;

static int scenario(const char *name)
{
	const char *value = getenv("MOCK_SCENARIO");
	return value && strcmp(value, name) == 0;
}

void tiepie_hw_init(void) { }
void tiepie_hw_fini(void) { fprintf(stderr, "mock: finalized\n"); }
tiepie_hw_bool tiepie_hw_is_initialized(void) { return TIEPIE_HW_BOOL_TRUE; }
tiepie_hw_status tiepie_hw_get_last_status(void) { return status; }
void tiepie_hw_devicelist_update(void) { status = TIEPIE_HW_STATUS_SUCCESS; }
tiepie_hw_handle tiepie_hw_devicelist_get_item_by_serial_number(uint32_t serial)
{
	status = TIEPIE_HW_STATUS_SUCCESS;
	return serial == 123 ? 1 : TIEPIE_HW_HANDLE_INVALID;
}
tiepie_hw_productid tiepie_hw_devicelistitem_get_product_id(tiepie_hw_handle item)
{
	(void)item;
	status = TIEPIE_HW_STATUS_SUCCESS;
	return scenario("wrong-product") ? TIEPIE_HW_PRODUCTID_HS3 : TIEPIE_HW_PRODUCTID_HS5;
}
tiepie_hw_handle tiepie_hw_devicelistitem_open_oscilloscope(tiepie_hw_handle item)
{ (void)item; status = TIEPIE_HW_STATUS_SUCCESS; return 2; }
void tiepie_hw_object_close(tiepie_hw_handle handle)
{ status = TIEPIE_HW_STATUS_SUCCESS; fprintf(stderr, "mock: closed %u\n", (unsigned)handle); }
double tiepie_hw_oscilloscope_get_sample_rate(tiepie_hw_handle scope)
{ (void)scope; status = TIEPIE_HW_STATUS_SUCCESS; fprintf(stderr, "mock: get rate\n"); return 1000000; }
double tiepie_hw_oscilloscope_set_sample_rate(tiepie_hw_handle scope, double value)
{
	(void)scope;
	status = scenario("operation-error") ? TIEPIE_HW_STATUS_UNSUCCESSFUL :
		scenario("adjusted") ? TIEPIE_HW_STATUS_VALUE_MODIFIED : TIEPIE_HW_STATUS_SUCCESS;
	fprintf(stderr, "mock: set rate\n");
	return value;
}
double tiepie_hw_oscilloscope_channel_get_range(tiepie_hw_handle scope, uint16_t ch)
{ (void)scope; (void)ch; status = TIEPIE_HW_STATUS_SUCCESS; fprintf(stderr, "mock: get range\n"); return 8; }
double tiepie_hw_oscilloscope_channel_set_range(tiepie_hw_handle scope, uint16_t ch, double value)
{ (void)scope; (void)ch; status = TIEPIE_HW_STATUS_SUCCESS; fprintf(stderr, "mock: set range\n"); return value; }
