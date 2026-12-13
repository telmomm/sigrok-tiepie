#include <libtiepie-hw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static tiepie_hw_status status;
static const tiepie_hw_version version = {
	.major = 1,
	.minor = 5,
	.patch = 7,
	.build = 0,
	.extra = "",
};

tiepie_hw_status tiepie_hw_get_last_status(void) { return status; }
const tiepie_hw_version *tiepie_hw_get_version(void)
{ status = TIEPIE_HW_STATUS_SUCCESS; return &version; }
void tiepie_hw_init(void) { }
void tiepie_hw_fini(void) { fprintf(stderr, "mock: finalized\n"); }
tiepie_hw_bool tiepie_hw_is_initialized(void) { return TIEPIE_HW_BOOL_TRUE; }
void tiepie_hw_devicelist_update(void) { status = TIEPIE_HW_STATUS_SUCCESS; }
uint32_t tiepie_hw_devicelist_get_count(void) { status = TIEPIE_HW_STATUS_SUCCESS; return 1; }
tiepie_hw_handle tiepie_hw_devicelist_get_item_by_index(uint32_t index)
{ (void)index; status = TIEPIE_HW_STATUS_SUCCESS; return 1; }
uint32_t tiepie_hw_devicelistitem_get_name(tiepie_hw_handle item, char *buffer, uint32_t length)
{
	const char *name = "Mock HS5";
	(void)item;
	status = TIEPIE_HW_STATUS_SUCCESS;
	if (buffer && length >= strlen(name) + 1)
		memcpy(buffer, name, strlen(name) + 1);
	return (uint32_t)strlen(name);
}
uint32_t tiepie_hw_devicelistitem_get_serial_number(tiepie_hw_handle item)
{
	(void)item;
	status = getenv("MOCK_SERIAL_ERROR") ? TIEPIE_HW_STATUS_UNSUCCESSFUL : TIEPIE_HW_STATUS_SUCCESS;
	return 123;
}
tiepie_hw_productid tiepie_hw_devicelistitem_get_product_id(tiepie_hw_handle item)
{ (void)item; status = TIEPIE_HW_STATUS_SUCCESS; return TIEPIE_HW_PRODUCTID_HS5; }
tiepie_hw_bool tiepie_hw_devicelistitem_can_open(tiepie_hw_handle item, uint32_t type)
{ (void)item; (void)type; status = TIEPIE_HW_STATUS_SUCCESS; fprintf(stderr, "mock: can open\n"); return TIEPIE_HW_BOOL_TRUE; }
tiepie_hw_handle tiepie_hw_devicelistitem_open_oscilloscope(tiepie_hw_handle item)
{ (void)item; status = TIEPIE_HW_STATUS_SUCCESS; fprintf(stderr, "mock: opened scope\n"); return 2; }
uint16_t tiepie_hw_oscilloscope_get_channel_count(tiepie_hw_handle scope)
{ (void)scope; status = TIEPIE_HW_STATUS_SUCCESS; return 2; }
uint32_t tiepie_hw_oscilloscope_get_measure_modes(tiepie_hw_handle scope)
{ (void)scope; status = TIEPIE_HW_STATUS_SUCCESS; return TIEPIE_HW_MM_BLOCK | TIEPIE_HW_MM_STREAM; }
void tiepie_hw_object_close(tiepie_hw_handle handle)
{ status = TIEPIE_HW_STATUS_SUCCESS; fprintf(stderr, "mock: closed %u\n", (unsigned)handle); }
