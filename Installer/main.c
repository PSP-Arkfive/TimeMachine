#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <pspsdk.h>
#include <pspkernel.h>
#include <psptypes.h>
#include <pspctrl.h>
#include <pspgum.h>

#include <vlf.h>
#include <kubridge.h>
#include <systemctrl.h>
#include <systemctrl_se.h>
#include <systemctrl_ark.h>

#include "menu_items.h"

PSP_MODULE_INFO("TM_Installer", 0x800, 0, 0);
PSP_HEAP_SIZE_KB(1024);
PSP_MAIN_THREAD_ATTR(0);

char boot_path[256];

static volatile int g_running = 1;

int selected_firmware = 0;
const char *selected_usbdevice_path;
int is_psvita = 0;
static int psp_model;
static char *cfw_names[FIRMWARE_OPTION_COUNT];
static const FirmwareOption *available_firmwares[FIRMWARE_OPTION_COUNT];
static char *firmware_names[FIRMWARE_OPTION_COUNT];
static char package_firmware_names[FIRMWARE_OPTION_COUNT][32];
static int cfw_count;
static int firmware_count;
static char *cefs[] = { "Install Time Machine for PS Vita" };
static char extract_tm_only_option[] = "Extract TM.PKG only";
static char extract_flash_only_option[] = "Extract FLASH package only";
static int secret_tools_unlocked;
enum {
	INSTALL_MODE_FULL,
	INSTALL_MODE_TM_PACKAGE,
	INSTALL_MODE_FLASH_PACKAGE
};
static int install_mode;

static unsigned int controller_buttons(void)
{
	SceCtrlData pad;
	memset(&pad, 0, sizeof(pad));
	if (sceCtrlPeekBufferPositive(&pad, 1) <= 0)
		return 0;
	return pad.Buttons;
}

static int secret_combo_pressed(void)
{
	unsigned int secret_combo =
		PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER | PSP_CTRL_TRIANGLE;
	return (controller_buttons() & secret_combo) == secret_combo;
}

int OnCancelInstall(int enter) {

	if(!enter)
		g_running = 0;
	return 0;
}
extern int ExtractFirmware(void);
extern const char *CheckFirmwareInputs(void);
extern char *GetFirmwareExtractError(void);
extern void FreeFirmwareBuffers(void);
extern void RemoveInstallProgress(void);
extern void InstallVita();
extern int CompleteInstallProgress(void);
extern int ExtractTMPackage(void);
extern int ExtractFlashPackage(void);
extern int HasFlashPackage(int target);
int main_menu(void);

#define PACKAGE_MENU_PAGE_SIZE 8
static int package_menu_page;
static int package_menu_count;

static int showPackageFirmwareMenu(void);
static int start_package_firmware_install(int sel);
int start_firmware_install(int sel);

static int OnPreviousPage(int page) {
	/* VLF's page-control cancellation must only run once per control. */
	vlfGuiCancelPreviousPageControl();
	return main_menu();
}

static int OnPackageNextPage(int page)
{
	(void)page;
	if (package_menu_page == 0 &&
	    package_menu_count > PACKAGE_MENU_PAGE_SIZE) {
		package_menu_page = 1;
		showPackageFirmwareMenu();
	}
	return VLF_EV_RET_NOTHING;
}

static int OnPackagePreviousPage(int page)
{
	(void)page;
	if (package_menu_page > 0) {
		package_menu_page = 0;
		showPackageFirmwareMenu();
		return VLF_EV_RET_NOTHING;
	}
	vlfGuiCancelPreviousPageControl();
	return main_menu();
}

static int showPackageFirmwareMenu(void)
{
	int start = package_menu_page * PACKAGE_MENU_PAGE_SIZE;
	int count = package_menu_count - start;
	if (count > PACKAGE_MENU_PAGE_SIZE)
		count = PACKAGE_MENU_PAGE_SIZE;
	if (count < 0)
		count = 0;

	vlfGuiCancelCentralMenu();
	vlfGuiCancelPreviousPageControl();
	vlfGuiCancelNextPageControl();
	vlfGuiCentralMenu(count, firmware_names + start, 0,
	                  start_package_firmware_install, 10, 10);
	vlfGuiPreviousPageControl(OnPackagePreviousPage);
	if (start + count < package_menu_count)
		vlfGuiNextPageControl(OnPackageNextPage);
	return 0;
}

static int start_package_firmware_install(int sel)
{
	return start_firmware_install(package_menu_page * PACKAGE_MENU_PAGE_SIZE + sel);
}

static int finish_text;
static char finish_message[160];
static char *finish_options[] = { "Back to main menu", "Exit" };
static int finish_progress_delay_pending;
static int finish_progress_error;

static int OnReturnToMainMenu(void *param) {
	vlfGuiBottomDialog(VLF_DI_CANCEL, -1, 1, 0, VLF_DEFAULT, OnCancelInstall);
	main_menu();
	return VLF_EV_RET_REMOVE_HANDLERS;
}

static int OnInstallChoice(int sel) {
	if (sel == 0) {
		if (vlfGuiAddEventHandler(0, -1, OnReturnToMainMenu, NULL) < 0) {
			vlfGuiMessageDialog("Failed to return to the main menu.", 1);
			return VLF_EV_RET_NOTHING;
		}
	} else {
		g_running = 0;
	}
	vlfGuiRemoveText(finish_text);
	return VLF_EV_RET_REMOVE_OBJECTS | VLF_EV_RET_REMOVE_HANDLERS;
}

static int OnInstallFinish(void *param) {
	int result = *(int *)param;
	if (result == 0 && install_mode != INSTALL_MODE_FULL &&
	    !finish_progress_delay_pending) {
		finish_progress_error = CompleteInstallProgress();
		finish_progress_delay_pending = 1;
		return VLF_EV_RET_DELAY | (500 << 16);
	}
	finish_progress_delay_pending = 0;
	char *error = GetFirmwareExtractError();
	RemoveInstallProgress();
	if (result == 0) {
		const char *message = "Installation complete.";
		if (install_mode == INSTALL_MODE_TM_PACKAGE)
			message = "TM.PKG extraction complete.";
		else if (install_mode == INSTALL_MODE_FLASH_PACKAGE)
			message = "FLASH package extraction complete.";
		if (finish_progress_error < 0)
			snprintf(finish_message, sizeof(finish_message),
			         "Extraction complete; progress update failed (%d).",
			         finish_progress_error);
		else
			snprintf(finish_message, sizeof(finish_message), "%s", message);
	} else if (error && error[0])
		snprintf(finish_message, sizeof(finish_message), "Error: %.150s", error);
	else
		snprintf(finish_message, sizeof(finish_message), "Installation failed.");
	finish_text = vlfGuiAddText(20, 50, finish_message);
	vlfGuiCentralMenu(2, finish_options, 0, OnInstallChoice, 10, 10);
	return VLF_EV_RET_REMOVE_HANDLERS;
}

int install_thread(SceSize args, void *argp) {
	if (is_psvita) {
		InstallVita();
		g_running = 0;
	} else {
		static int result;
		if (install_mode == INSTALL_MODE_TM_PACKAGE)
			result = ExtractTMPackage();
		else if (install_mode == INSTALL_MODE_FLASH_PACKAGE)
			result = ExtractFlashPackage();
		else
			result = ExtractFirmware();
		FreeFirmwareBuffers();
		if (result == 0)
			sceKernelDelayThread(500000);
		vlfGuiAddEventHandler(0, install_mode == INSTALL_MODE_FULL ? -1 : 0,
		                      OnInstallFinish, &result);
	}
	return sceKernelExitDeleteThread(0);

}

int ExtractFW(int sel) { 
	finish_progress_delay_pending = 0;
	finish_progress_error = 0;
	int install_thid = sceKernelCreateThread("install_thread", install_thread, 0x18, 0x10000, 0, NULL);
	if (install_thid < 0) {
		vlfGuiMessageDialog("Failed to create installer thread.", 1);
		return VLF_EV_RET_NOTHING;
	}
	if (sceKernelStartThread(install_thid, 0, 0) < 0) {
		sceKernelDeleteThread(install_thid);
		vlfGuiMessageDialog("Failed to start installer thread.", 1);
		return VLF_EV_RET_NOTHING;
	}

    return VLF_EV_RET_REMOVE_HANDLERS;
}
int LoadStartModule(char *module, int partition)
{
    SceUID mod = kuKernelLoadModule(module, 0, NULL);

    if (mod < 0)
        return mod;

    return sceKernelStartModule(mod, 0, NULL, NULL, NULL);
}


int start_firmware_install(int sel) {
	selected_firmware = available_firmwares[sel]->target;
	selected_usbdevice_path = available_firmwares[sel]->usbdevice_path;
	if (install_mode != INSTALL_MODE_FULL)
		return ExtractFW(sel);
	const char *missing = CheckFirmwareInputs();
	if (missing) {
		vlfGuiMessageDialog((char *)missing, 1);
		return VLF_EV_RET_NOTHING;
	}
	return ExtractFW(sel);
}

int firmware_select(int sel) {
	install_mode = INSTALL_MODE_FULL;
	if (secret_tools_unlocked) {
		if (strcmp(cfw_names[sel], extract_tm_only_option) == 0)
			install_mode = INSTALL_MODE_TM_PACKAGE;
		else if (strcmp(cfw_names[sel], extract_flash_only_option) == 0)
			install_mode = INSTALL_MODE_FLASH_PACKAGE;
	}
	firmware_count = 0;
	for (unsigned int i = 0; i < FIRMWARE_OPTION_COUNT; i++) {
		if (psp_model < firmware_options[i].min_model ||
		    psp_model > firmware_options[i].max_model ||
		    (install_mode == INSTALL_MODE_FULL &&
		     strcmp(cfw_names[sel], firmware_options[i].cfw) != 0) ||
		    (install_mode == INSTALL_MODE_FLASH_PACKAGE &&
		     !HasFlashPackage(firmware_options[i].target)))
			continue;
		available_firmwares[firmware_count] = &firmware_options[i];
		if (install_mode != INSTALL_MODE_FULL) {
			int written = snprintf(package_firmware_names[firmware_count],
			                       sizeof(package_firmware_names[firmware_count]),
			                       "%s %s", firmware_options[i].cfw,
			                       firmware_options[i].name);
			if (written < 0 ||
			    written >= (int)sizeof(package_firmware_names[firmware_count])) {
				vlfGuiMessageDialog("Firmware menu label is too long.", 1);
				return 0;
			}
			firmware_names[firmware_count] =
				package_firmware_names[firmware_count];
		} else {
			firmware_names[firmware_count] = firmware_options[i].name;
		}
		firmware_count++;
	}
	if (!firmware_count) {
		vlfGuiMessageDialog("No firmware supports this PSP model.", 1);
		return 0;
	}
	vlfGuiCancelNextPageControl();
	vlfGuiCancelCentralMenu();
	if (install_mode == INSTALL_MODE_FULL) {
		vlfGuiPreviousPageControl(OnPreviousPage);
		vlfGuiCentralMenu(firmware_count, firmware_names, 0,
		                  start_firmware_install, 10, 10);
	} else {
		package_menu_page = 0;
		package_menu_count = firmware_count;
		showPackageFirmwareMenu();
	}

	return 0;

}

int main_menu() {
	vlfGuiCancelCentralMenu();
	install_mode = INSTALL_MODE_FULL;
	if (is_psvita) {
		vlfGuiCentralMenu(1, cefs, 0, ExtractFW, 10, 10);
	} else {
		cfw_count = 0;
		for (unsigned int i = 0; i < FIRMWARE_OPTION_COUNT; i++) {
			if (psp_model < firmware_options[i].min_model ||
			    psp_model > firmware_options[i].max_model)
				continue;
			int j;
			for (j = 0; j < cfw_count; j++)
				if (strcmp(cfw_names[j], firmware_options[i].cfw) == 0)
					break;
			if (j == cfw_count)
				cfw_names[cfw_count++] = firmware_options[i].cfw;
		}
		if (secret_tools_unlocked && cfw_count < FIRMWARE_OPTION_COUNT)
			cfw_names[cfw_count++] = extract_tm_only_option;
		if (secret_tools_unlocked && cfw_count < FIRMWARE_OPTION_COUNT)
			cfw_names[cfw_count++] = extract_flash_only_option;
		if (!cfw_count) {
			vlfGuiMessageDialog("No firmware supports this PSP model.", 1);
			g_running = 0;
			return 0;
		}
		vlfGuiCentralMenu(cfw_count, cfw_names, 0, firmware_select, 10, 10);
	}
	return 0;
}


void setup_ui() {
	int title = vlfGuiAddText(0, 0, "TM Installer");
	vlfGuiSetTitleBar(title, 0, 1, 0);
	vlfGuiSetBackgroundPlane(0x00000000);
	vlfGuiSystemSetup(1,1,1);
	vlfGuiSetModelResource("system_plugin_bg", "mdl_bg");
	ScePspFMatrix4 matrix;
    ScePspFVector3 scale;
    
    scale.x = scale.y = scale.z = 8.5f;
    gumLoadIdentity(&matrix);
    gumScale(&matrix, &scale);
    vlfGuiSetModelWorldMatrix(&matrix);

    vlfGuiBottomDialog(VLF_DI_CANCEL, -1, 1, 0, VLF_DEFAULT, OnCancelInstall);
}

int isVita(){
	SEConfig config;
	sctrlSEGetConfig(&config);

	if (config.adr.magic[0] == SECONFIG_MAGIC_EPI1 && config.adr.magic[1] == SECONFIG_MAGIC_EPI2)
		return 1;
	else if (config.ark.magic == ARK_CONFIG_MAGIC){
		ARKConfig ark_config;
		sctrlArkGetConfig(&ark_config);
		return IS_VITA_ADR(&ark_config);
	}
	return 0;
}

int app_main(int args, char *argv[]) {

	is_psvita = isVita();
	if (!is_psvita) {
		sceCtrlSetSamplingCycle(0);
		sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
	}
	setup_ui();

	if (!is_psvita) {
		for (int i = 0; i < 50 && !secret_tools_unlocked; i++) {
			secret_tools_unlocked = secret_combo_pressed();
			if (!secret_tools_unlocked)
				sceKernelDelayThread(10000);
		}

		psp_model = kuKernelGetModel();
		if (psp_model < 0) {
			vlfGuiMessageDialog("Failed to determine PSP model.", 1);
			sceKernelExitGame();
			return 0;
		}
		int mod = LoadStartModule("libpsardumper.prx", PSP_MEMORY_PARTITION_KERNEL);
		if(mod<0)
			vlfGuiMessageDialog("libpspsardumper.prx failed to load", 0);
		mod = LoadStartModule("pspdecrypt.prx", PSP_MEMORY_PARTITION_KERNEL);
		if(mod<0)
			vlfGuiMessageDialog("pspdecrypt.prx failed to load", 0);
		mod = LoadStartModule("tmtype6decrypt.prx", PSP_MEMORY_PARTITION_KERNEL);
		if(mod<0)
			vlfGuiMessageDialog("tmtype6decrypt.prx failed to load", 0);
	}
	
	main_menu();
	
	while(g_running) {
		if (!is_psvita && !secret_tools_unlocked && secret_combo_pressed()) {
			secret_tools_unlocked = 1;
			main_menu();
		}
		vlfGuiDrawFrame();
	}
	sceKernelExitGame();
	return 0;
}

