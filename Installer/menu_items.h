#ifndef __MENU_UI__
#define __MENU_UI__

typedef struct {
	char *cfw;
	char *name;
	int target;
	int min_model;
	int max_model;
	const char *usbdevice_path;
} FirmwareOption;

enum {
	TARGET_661_PRO, TARGET_661_LME, TARGET_DCARK, TARGET_150,
	TARGET_V661_ARK, TARGET_V661_EPI, TARGET_V661_TN,
	TARGET_620_PRO, TARGET_620_LME, TARGET_639_PRO, TARGET_639_LME,
	TARGET_500_M33, TARGET_550_M33, TARGET_570_M33, TARGET_660TT_ARK,
	TARGET_502TT_M33, TARGET_555TT_M33, TARGET_401_M33, TARGET_401TT_M33,
	TARGET_420_M33, TARGET_421_M33,
	TARGET_COUNT
};

static const FirmwareOption firmware_options[] = {
	{ "PRO-D", "6.61", TARGET_661_PRO, PSP_1000, PSP_STREET, "/kd/_usbdevice.prx" },
	{ "PRO-D", "6.39", TARGET_639_PRO, PSP_1000, PSP_9000, "/kd/_usbdevice.prx" },
	{ "PRO-D", "6.20", TARGET_620_PRO, PSP_1000, PSP_GO, "/kd/_usbdevice.prx" },
	{ "LME-3", "6.61", TARGET_661_LME, PSP_1000, PSP_STREET, "/kd/usbdev.prx" },
	{ "LME-3", "6.39", TARGET_639_LME, PSP_1000, PSP_9000, "/kd/usbdev.prx" },
	{ "LME-3", "6.20", TARGET_620_LME, PSP_1000, PSP_GO, "/kd/usbdev.prx" },
	{ "M33-8", "5.70", TARGET_570_M33, PSP_4000, PSP_GO, "/kd/usbdev.prx" },
	{ "M33-8", "5.50", TARGET_550_M33, PSP_1000, PSP_3000, "/kd/usbdev.prx" },
	{ "M33-8", "5.00", TARGET_500_M33, PSP_1000, PSP_3000, "/kd/usbdev.prx" },
	{ "M33-8", "4.21", TARGET_421_M33, PSP_3000, PSP_3000, "/kd/usbdev.prx" },
	{ "M33-8", "4.20", TARGET_420_M33, PSP_3000, PSP_3000, "/kd/usbdev.prx" },
	{ "M33-8", "4.01", TARGET_401_M33, PSP_1000, PSP_2000, "/kd/usbdev.prx" },
	{ "M33-8", "5.55 Testing Tool", TARGET_555TT_M33, PSP_1000, PSP_1000, NULL },
	{ "M33-8", "5.02 Testing Tool", TARGET_502TT_M33, PSP_1000, PSP_1000, NULL },
	{ "M33-8", "4.01 Testing Tool", TARGET_401TT_M33, PSP_1000, PSP_1000, NULL },
	{ "ARK-5", "1.50", TARGET_150, PSP_1000, PSP_1000, NULL },
	{ "ARK-5", "6.60 Testing Tool", TARGET_660TT_ARK, PSP_1000, PSP_1000, NULL },
};

#define FIRMWARE_OPTION_COUNT (sizeof(firmware_options) / sizeof(firmware_options[0]))

#endif
