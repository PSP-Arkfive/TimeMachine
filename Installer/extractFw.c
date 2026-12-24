#include <pspsdk.h>
#include <pspkernel.h>
#include <psppower.h>
#include <psperror.h>
#include <cfwmacros.h>
#include <string.h>
#include <libpsardumper.h>
#include <pspdecrypt.h>
#include <vlf.h>
#include <stdlib.h>
#include <stdio.h>
#include <pspiofilemgr.h>
#include <psputils.h>
#include <kubridge.h>
#include <systemctrl.h>
#include "menu_items.h"
#include "psar_table.h"
#include "cipl_package.h"
#include "install_error.h"
#include "updater.h"
#include "updater_path.h"
#include "psar_stream.h"
#include "ipl_input.h"
#include "firmware420_zip.h"

static char flash_table[14][PSAR_MODEL_TABLE_SIZE];
static int flash_table_size[14];
static u8 *g_dataPSAR;
static u8 *g_dataOut;
static u8 *g_dataOut2;
static int PSAR_BUFFER_SIZE;
void *malloc64(int size);
static const int SMALL_BUFFER_SIZE = 2500000;
static int et;
static int progress_bar, progress_text;
static volatile int progress;
static int target_reboot_extracted;
static char firmware_extract_error[192];
static int extract_log_initialized;

int StartInstallProgress(char *status)
{
    vlfGuiCancelCentralMenu();
    vlfGuiCancelPreviousPageControl();
    vlfGuiCancelBottomDialog();
    et = vlfGuiAddText(20, 50, status);
    progress = 0;
    progress_bar = vlfGuiAddProgressBar(136);
    progress_text = vlfGuiAddText(240, 148, "0%");
    vlfGuiSetTextAlignment(progress_text, VLF_ALIGNMENT_CENTER);
    return et;
}

static int UpdateProgress(void *param)
{
    static char text[8];
    int value = progress;
    snprintf(text, sizeof(text), "%d%%", value);
    vlfGuiProgressBarSetProgress(progress_bar, value);
    vlfGuiSetText(progress_text, text);
    return VLF_EV_RET_REMOVE_HANDLERS;
}

int CompleteInstallProgress(void)
{
    static char text[] = "100%";
    progress = 100;
    int result = vlfGuiProgressBarSetProgress(progress_bar, 100);
    vlfGuiSetText(progress_text, text);
    return result;
}

void SetInstallProgress(int value)
{
    if (value > 100)
        value = 100;
    if (value > progress) {
        progress = value;
        vlfGuiAddEventHandler(0, -2, UpdateProgress, NULL);
    }
}

void RemoveInstallProgress(void)
{
    while (vlfGuiRemoveEventHandler(UpdateProgress) == 0) {}
    vlfGuiRemoveProgressBar(progress_bar);
    vlfGuiRemoveText(progress_text);
    vlfGuiRemoveText(et);
}

void FreeFirmwareBuffers(void)
{
    free(g_dataOut);
    free(g_dataOut2);
    free(g_dataPSAR);
    g_dataOut = NULL;
    g_dataOut2 = NULL;
    g_dataPSAR = NULL;
}


#define PSAR_SIZE_150    10149440
#define ARK150_TARGET TARGET_150

int Install150Files(u8 *scratch, int scratch_size, u8 *out, u8 *out2, int out_size);
int Check150Files(u8 *scratch, int scratch_size);
int getReboot(u8 *input, u8 *output, int size, int capacity, int decompress);
const char *GetRebootError(void);

static const char *loadexecRebootSuffix(const char *filename, const char *version)
{
    if (version && strcmp(version, "4.01") == 0 &&
        strcmp(filename, "loadexec.prx") == 0)
        return "01g.prx";
    if (strncmp(filename, "loadexec_", 9) == 0 && strstr(filename, ".prx"))
        return filename + 9;
    return NULL;
}

static int psarTableMode(const char *version)
{
    if (strcmp(version, "4.01") == 0)
        return 2;
    return version[0] == '5' ? 3 : 4;
}

static int iplModelMatches(const char *name, const char *version, int model)
{
    if ((model == 1 && strstr(name, "01g")) ||
        (model == 2 && strstr(name, "02g")))
        return 1;
    if (version && strcmp(version, "4.01") == 0)
        return (model == 1 && strcmp(name, "ipl:/nandipl_psp1000.bin") == 0) ||
               (model == 2 && strcmp(name, "ipl:/nandipl_psp02h.ipl") == 0);
    return 0;
}

int WriteFile(char *file, void *buf, int size);
extern int ExtractTM150Package(void);
extern int ExtractFlash150Package(void);

extern int selected_firmware;
extern const char *selected_usbdevice_path;
extern char boot_path[];
void createFolders(char *firmware);

char *TM_PATH[TARGET_COUNT] = {
	[TARGET_661_PRO] = "ms0:/TM/661PRO",
	[TARGET_661_LME] = "ms0:/TM/661LME",
	[TARGET_DCARK] = "ms0:/TM/DCARK",
	[TARGET_150] = "ms0:/TM/DCARK/150",
	[TARGET_V661_ARK] = "ms0:/TM/V661ARK",
	[TARGET_V661_EPI] = "ms0:/TM/V661EPI",
	[TARGET_V661_TN] = "ms0:/TM/V661TN",
	[TARGET_620_PRO] = "ms0:/TM/620PRO",
	[TARGET_620_LME] = "ms0:/TM/620LME",
	[TARGET_639_PRO] = "ms0:/TM/639PRO",
	[TARGET_639_LME] = "ms0:/TM/639LME",
	[TARGET_500_M33] = "ms0:/TM/500M33",
	[TARGET_550_M33] = "ms0:/TM/550M33",
	[TARGET_570_M33] = "ms0:/TM/570M33",
	[TARGET_660TT_ARK] = "ms0:/TM/660TTARK",
	[TARGET_502TT_M33] = "ms0:/TM/502TTM33",
	[TARGET_555TT_M33] = "ms0:/TM/555TTM33",
	[TARGET_401_M33] = "ms0:/TM/401M33",
	[TARGET_401TT_M33] = "ms0:/TM/401TTM33",
	[TARGET_420_M33] = "ms0:/TM/420M33",
	[TARGET_421_M33] = "ms0:/TM/421M33",
};

static int writeExtractLog(const char *message)
{
    char path[256];
    if (snprintf(path, sizeof(path), "%s/extract.log",
                 TM_PATH[selected_firmware]) >= (int)sizeof(path))
        return -1;

    int flags = PSP_O_WRONLY | PSP_O_CREAT;
    if (extract_log_initialized) {
        flags |= PSP_O_APPEND;
    } else {
        sceIoRemove(path);
        flags |= PSP_O_TRUNC;
    }

    SceUID fd = sceIoOpen(path, flags, 0777);
    if (fd < 0)
        return fd;

    int length = strlen(message);
    int written = sceIoWrite(fd, message, length);
    int close_result = sceIoClose(fd);
    if (written != length || close_result < 0)
        return -1;

    extract_log_initialized = 1;
    return 0;
}

char *GetFirmwareExtractError(void)
{
    return firmware_extract_error;
}

void SetInstallError(const char *message)
{
    if (!firmware_extract_error[0])
        snprintf(firmware_extract_error, sizeof(firmware_extract_error), "%s", message);
}
static int failExtractPrxs(const char *stage, int result)
{
    snprintf(firmware_extract_error, sizeof(firmware_extract_error),
             "%s (result=%d)", stage, result);
    return -1;
}

static const struct {
	const char *version;
	const char *updater;
	const char *go_updater;
	const char *archive; // NULL: no CFW flash package yet
	const char *cipl_archive;
	int needs_reboot;
	// Older PSARs use IDs 00010 and up for files, not model tables.
	int max_table_id;
} firmware_files[TARGET_COUNT] = {
	[TARGET_661_PRO] = { "6.61", "661.PBP", "661GO.PBP", "FLASH661.PRO", NULL, 0, 11 },
	[TARGET_661_LME] = { "6.61", "661.PBP", "661GO.PBP", "FLASH661.LME", NULL, 0, 11 },
	[TARGET_620_PRO] = { "6.20", "620.PBP", "620GO.PBP", "FLASH620.PRO", "CIPL620.PRO", 1, 9 },
	[TARGET_620_LME] = { "6.20", "620.PBP", "620GO.PBP", "FLASH620.LME", "CIPL620.LME", 1, 9 },
	[TARGET_639_PRO] = { "6.39", "639.PBP", "639GO.PBP", "FLASH639.PRO", "CIPL639.PRO", 1, 9 },
	[TARGET_639_LME] = { "6.39", "639.PBP", "639GO.PBP", "FLASH639.LME", "CIPL639.LME", 1, 9 },
	[TARGET_500_M33] = { "5.00", "500.PBP", "500.PBP", "FLASH500.M33", "CIPL500.M33", 1, 9 },
	[TARGET_550_M33] = { "5.50", "550.PBP", "550.PBP", "FLASH550.M33", "CIPL550.M33", 1, 9 },
	// 5.70 shipped only preinstalled: raw PSAR files with named entries instead of tables
	[TARGET_570_M33] = { "5.70", "570.PSAR", "570GO.PSAR", "FLASH570.M33", "CIPL570.M33", 1, 0 },
	[TARGET_660TT_ARK] = { "6.60", "660TT.PBP", "660TT.PBP", "FLASH0.ARK", NULL, 1, 11 },
	[TARGET_502TT_M33] = { "5.02", "502TT.PBP", "502TT.PBP", "FLASH502TT.M33", "CIPL502TT.M33", 1, 9 },
	[TARGET_555TT_M33] = { "5.55", "555TT.PBP", "555TT.PBP", "FLASH555TT.M33", "CIPL555TT.M33", 1, 9 },
	[TARGET_401_M33] = { "4.01", "401.PBP", "401.PBP", "FLASH401.M33", "CIPL401.M33", 1, 9 },
	[TARGET_401TT_M33] = { "4.01", "401TT.PBP", "401TT.PBP", "FLASH401TT.M33", "CIPL401TT.M33", 1, 9 },
	[TARGET_420_M33] = { "4.20", "420.ZIP", "420.ZIP", "FLASH420.M33", "CIPL420.M33", 1, 0 },
	[TARGET_421_M33] = { "4.21", "421.ZIP", "421.ZIP", "FLASH421.M33", "CIPL421.M33", 1, 0 },
};

static int isM33Early03g(int target)
{
    return target == TARGET_420_M33 || target == TARGET_421_M33;
}

static int isTestingToolTarget(int target)
{
	return target == TARGET_660TT_ARK || target == TARGET_502TT_M33 ||
	       target == TARGET_555TT_M33 || target == TARGET_401TT_M33;
}

int HasFlashPackage(int target)
{
	if (target == TARGET_150)
		return 1;
	return target >= TARGET_661_PRO && target < TARGET_COUNT &&
	       firmware_files[target].archive != NULL;
}

static int targetSupportsModel(int target, int model)
{
    if (isM33Early03g(target))
        return model == PSP_3000;
    if (target == TARGET_401TT_M33)
        return model == PSP_1000;
    return target != TARGET_401_M33 || model == PSP_1000 || model == PSP_2000;
}

static const char *unsupportedModelMessage(int target)
{
    if (target == TARGET_420_M33)
        return "Unsupported 4.20 PSP model";
    if (target == TARGET_421_M33)
        return "Unsupported 4.21 PSP model";
    if (target == TARGET_401TT_M33)
        return "Unsupported 4.01 Testing Tool PSP model";
    return "Unsupported 4.01 PSP model";
}


int is5Dnum(char *str) {
    int len = strlen(str);
    if (len != 5)
        return 0;

    int i;
    for (i = 0; i < len; i++) {
        if (str[i] < '0' || str[i] > '9')
            return 0;
    }

    return 1;
}


static int isDirectPsarName(const char *name)
{
    return strncmp(name, "flash0:/", 8) == 0 || strncmp(name, "ipl:/", 5) == 0;
}

static SceUID openFirmware420(int *is_psar)
{
    const char *psar = selected_firmware == TARGET_421_M33 ? "ms0:/421.PSAR" : "ms0:/420.PSAR";
    const char *zip = selected_firmware == TARGET_421_M33 ? "ms0:/421.ZIP" : "ms0:/420.ZIP";
    SceUID fd = sceIoOpen(psar, PSP_O_RDONLY, 0);
    if (fd >= 0) {
        *is_psar = 1;
        return fd;
    }
    if (fd != (int)SCE_ERROR_ERRNO_ENOENT)
        return fd;
    *is_psar = 0;
    return sceIoOpen(zip, PSP_O_RDONLY, 0);
}

static int validateFirmware420Psar(SceUID fd, SceOff file_size)
{
    unsigned char header[0x120];
    const char *version = selected_firmware == TARGET_421_M33 ?
                          "333,3,3,3,3,4.21" : "333,3,3,3,3,4.20";
    if (file_size < sizeof(header) ||
        sceIoLseek(fd, 0, PSP_SEEK_SET) != 0 ||
        sceIoRead(fd, header, sizeof(header)) != sizeof(header) ||
        memcmp(header, "PSAR", 4) != 0 ||
        memcmp(header + 0x20, version, strlen(version) + 1) != 0)
        return -1;

    u32 second_size = updaterWord(header + 0xA0);
    if (!second_size || second_size > SMALL_BUFFER_SIZE ||
        second_size > file_size - sizeof(header))
        return -1;
    SceOff position = sizeof(header) + second_size;
    int files = 0;
    while (position < file_size) {
        unsigned char entry[0x110];
        if (file_size - position < sizeof(entry) ||
            sceIoLseek(fd, position, PSP_SEEK_SET) != position ||
            sceIoRead(fd, entry, sizeof(entry)) != sizeof(entry))
            return -1;
        const char *name = (const char *)entry + 4;
        const char *end = memchr(name, '\0', 124);
        u32 packed = updaterWord(entry + 0x104);
        u32 expanded = updaterWord(entry + 0x108);
        if (!end || end == name || !isDirectPsarName(name) ||
            strstr(name, "..") || strchr(name, '\\') ||
            updaterWord(entry + 0x100) != 0 ||
            packed > SMALL_BUFFER_SIZE || expanded > SMALL_BUFFER_SIZE ||
            (expanded == 0 && packed != 0) ||
            packed > file_size - position - sizeof(entry))
            return -1;
        position += sizeof(entry) + packed;
        files++;
    }
    return files > 0 ? 0 : -1;
}

static int FindTablePath150(const char *table, int size, const char *number, char *out)
{
    for (int i = 0; i + 6 < size; i++) {
        if (strncmp(number, table + i, 5) != 0)
            continue;
        int j = 0, k = 0;
        while (i + 6 + j < size && (unsigned char)table[i + 6 + j] >= 0x20) {
            if (k >= 126)
                return 0;
            if ((j == 6 && !strncmp(table + i + 6, "flash", 5)) ||
                (j == 3 && !strncmp(table + i + 6, "ipl", 3))) {
                out[k++] = ':';
                out[k++] = '/';
            } else {
                out[k++] = table[i + 6 + j];
            }
            j++;
        }
        if (i + 6 + j >= size)
            return 0;
        out[k] = '\0';
        return 1;
    }
    return 0;
}

static int Extract150Entry(char *name, int size)
{
    int table = -1;
    if (strncmp(name, "com:", 4) == 0) table = 0;
    else if (strncmp(name, "01g:", 4) == 0) table = 1;
    else if (strncmp(name, "02g:", 4) == 0) table = 2;

    if (table >= 0) {
        if (strcmp(name + 4, "00000") == 0) {
            int table_size = pspDecryptTable(g_dataOut2, g_dataOut, size, 0);
            if (table_size <= 0 || table_size > sizeof(flash_table[table]))
                return -1;
            memcpy(flash_table[table], g_dataOut2, table_size);
            flash_table_size[table] = table_size;
            return 0;
        }
        if (!flash_table_size[table] ||
            !FindTablePath150(flash_table[table], flash_table_size[table], name + 4, name))
            return -1;
    }

    if (strncmp(name, "flash0:/", 8) != 0)
        return 0;
    if (strstr(name, ".."))
        return -1;

    char path[256];
    if (snprintf(path, sizeof(path), "%s/%s", TM_PATH[ARK150_TARGET], name + 8) >= sizeof(path))
        return -1;
    for (char *p = path + strlen(TM_PATH[ARK150_TARGET]) + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            SceIoStat stat;
            if (sceIoGetstat(path, &stat) < 0 && sceIoMkdir(path, 0777) < 0)
                return -1;
            *p = '/';
        }
    }
    return WriteFile(path, g_dataOut2, size) == size ? 0 : -1;
}

#define TM_PSP_FILE_COUNT 3

static int tmFileIndex(const char *name)
{
    if (strcmp(name, "/TM/tmctrl.prx") == 0)
        return 0;
    const char *dir = TM_PATH[selected_firmware] + 4;
    size_t len = strlen(dir);
    if (strncmp(name, dir, len) == 0) {
        if (strcmp(name + len, "/reboot.prx") == 0) return 1;
        if (strcmp(name + len, "/tmhlpr.prx") == 0) return 2;
    }
    return -1;
}

#include "extract_archive.h"

static int ensurePackageDirectory(const char *path)
{
    SceIoStat stat;
    if (sceIoGetstat(path, &stat) >= 0)
        return FIO_S_ISDIR(stat.st_mode) ? 0 : -1;
    return sceIoMkdir(path, 0777);
}

int ExtractTMPackage(void)
{
    firmware_extract_error[0] = '\0';
    StartInstallProgress("Extracting TM.PKG only...");

    if (selected_firmware < 0 || selected_firmware >= TARGET_COUNT ||
        !TM_PATH[selected_firmware])
        return failExtractPrxs("Invalid firmware target for TM.PKG extraction", -1);

    int model = kuKernelGetModel();
    if (model < 0)
        return failExtractPrxs("Could not determine PSP model", model);
    if (!targetSupportsModel(selected_firmware, model))
        return failExtractPrxs(unsupportedModelMessage(selected_firmware), model);

    int result = sceIoChdir(boot_path);
    if (result < 0)
        return failExtractPrxs("Could not enter installer directory", result);
    if ((result = ensurePackageDirectory("ms0:/TM")) < 0 ||
        (selected_firmware == TARGET_150 &&
         (result = ensurePackageDirectory("ms0:/TM/DCARK")) < 0) ||
        (result = ensurePackageDirectory(TM_PATH[selected_firmware])) < 0)
        return failExtractPrxs("Could not create TM.PKG destination directory", result);

    SetInstallProgress(5);
    if ((selected_firmware == TARGET_150
             ? ExtractTM150Package()
             : extractArchive("TM.PKG", "ms0:", ARCHIVE_TM, model, 5, 99)) < 0)
        return failExtractPrxs("TM.PKG is missing required modules or could not be extracted", -1);

    SetInstallProgress(99);
    SetInstallProgress(100);
    return 0;
}

int ExtractFlashPackage(void)
{
    firmware_extract_error[0] = '\0';
    StartInstallProgress("Extracting FLASH package only...");

    if (!HasFlashPackage(selected_firmware) || !TM_PATH[selected_firmware])
        return failExtractPrxs("No FLASH package is available for this firmware", -1);

    int model = kuKernelGetModel();
    if (model < 0)
        return failExtractPrxs("Could not determine PSP model", model);
    if (!targetSupportsModel(selected_firmware, model))
        return failExtractPrxs(unsupportedModelMessage(selected_firmware), model);

    int result = sceIoChdir(boot_path);
    if (result < 0)
        return failExtractPrxs("Could not enter installer directory", result);

    createFolders(NULL);
    SetInstallProgress(5);
    if (selected_firmware == TARGET_150)
        result = ExtractFlash150Package();
    else {
        enum ArchiveType archive_type = (selected_firmware == TARGET_401_M33 ||
                                        selected_firmware == TARGET_401TT_M33) ?
                                        ARCHIVE_CFW_401 : ARCHIVE_CFW;
        if (isM33Early03g(selected_firmware))
            archive_type = selected_firmware == TARGET_421_M33 ? ARCHIVE_CFW_421 : ARCHIVE_CFW_420;
        result = extractArchive(firmware_files[selected_firmware].archive,
                                TM_PATH[selected_firmware], archive_type, model, 5, 99);
    }
    if (result < 0)
        return failExtractPrxs("FLASH package is missing or could not be extracted", result);

    SetInstallProgress(99);
    SetInstallProgress(100);
    return 0;
}

static int InstallUsbDevice(void)
{
    char source[320], destination[320];
    if (snprintf(source, sizeof(source), "%s/usbdevice.prx", boot_path) >= (int)sizeof(source) ||
        snprintf(destination, sizeof(destination), "%s%s", TM_PATH[selected_firmware],
                 selected_usbdevice_path) >= (int)sizeof(destination))
        return -1;
    SceUID input = sceIoOpen(source, PSP_O_RDONLY, 0);
    if (input < 0)
        return -1;
    SceUID output = sceIoOpen(destination, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (output < 0) {
        sceIoClose(input);
        return -1;
    }

    int result = -1;
    int copied = 0;
    int read;
    while ((read = sceIoRead(input, g_dataOut, 16 * 1024)) > 0) {
        if (sceIoWrite(output, g_dataOut, read) != read)
            goto done;
        copied = 1;
        scePowerTick(0);
    }
    if (read == 0 && copied)
        result = 0;
done:
    if (sceIoClose(output) < 0)
        result = -1;
    if (sceIoClose(input) < 0)
        result = -1;
    if (result < 0)
        sceIoRemove(destination);
    return result;
}

static void UpdateFirmware420ZipProgress(unsigned int percentage)
{
    SetInstallProgress(5 + (int)(80U * percentage / 100));
}

static int ExtractFirmware420(void)
{
    const char *destination = TM_PATH[selected_firmware];
    const char *version = firmware_files[selected_firmware].version;
    const char *zip = selected_firmware == TARGET_421_M33 ? "ms0:/421.ZIP" : "ms0:/420.ZIP";
    int result = ensurePackageDirectory("ms0:/TM");
    if (result < 0 || (result = ensurePackageDirectory(destination)) < 0)
        return failExtractPrxs("Could not create firmware destination directory", result);
    createFolders(NULL);
    SetInstallProgress(5);
    if (extractFirmwareZip(zip, destination, version, firmware_extract_error,
                           sizeof(firmware_extract_error),
                           UpdateFirmware420ZipProgress) < 0)
        return -1;

    g_dataOut = malloc64(SMALL_BUFFER_SIZE);
    g_dataOut2 = malloc64(SMALL_BUFFER_SIZE);
    if (!g_dataOut || !g_dataOut2)
        return failExtractPrxs("Not enough memory to extract reboot", -1);
    char path[128];
    snprintf(path, sizeof(path), "%s/kd/loadexec_03g.prx", destination);
    SceUID fd = sceIoOpen(path, PSP_O_RDONLY, 0);
    if (fd < 0)
        return failExtractPrxs("Could not open firmware LoadExec", fd);
    SceOff length = sceIoLseek(fd, 0, PSP_SEEK_END);
    int valid = length > 0 && length <= SMALL_BUFFER_SIZE &&
                sceIoLseek(fd, 0, PSP_SEEK_SET) == 0 &&
                sceIoRead(fd, g_dataOut2, (unsigned int)length) == length;
    if (sceIoClose(fd) < 0)
        valid = 0;
    if (!valid)
        return failExtractPrxs("Could not read firmware LoadExec", -1);
    result = getReboot(g_dataOut2, g_dataOut, (int)length, SMALL_BUFFER_SIZE, 1);
    if (result <= 0) {
        snprintf(firmware_extract_error, sizeof(firmware_extract_error),
                 "%s reboot extraction failed: %.130s", version, GetRebootError());
        return -1;
    }
    if (result > 0x20000)
        return failExtractPrxs("Firmware reboot exceeds maximum size", result);
    snprintf(path, sizeof(path), "%s/reboot_03g.bin", destination);
    fd = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (fd < 0)
        return failExtractPrxs("Could not create firmware reboot", fd);
    int written = sceIoWrite(fd, g_dataOut2, result);
    int closed = sceIoClose(fd);
    if (written != result || closed < 0) {
        sceIoRemove(path);
        return failExtractPrxs("Could not write firmware reboot", written);
    }

    SetInstallProgress(85);
    result = sceIoChdir(boot_path);
    if (result < 0)
        return failExtractPrxs("Could not enter installer directory", result);
    char text[64];
    snprintf(text, sizeof(text), "Extracting %s", firmware_files[selected_firmware].archive);
    vlfGuiSetText(et, text);
    enum ArchiveType archive_type = selected_firmware == TARGET_421_M33 ?
                                    ARCHIVE_CFW_421 : ARCHIVE_CFW_420;
    if (extractArchive(firmware_files[selected_firmware].archive, destination, archive_type, PSP_3000, 85, 91) < 0)
        return failExtractPrxs("CFW package is missing required firmware files", -1);
    vlfGuiSetText(et, "Installing Memory Stick IPL...");
    if (extractArchive(firmware_files[selected_firmware].cipl_archive, destination, ARCHIVE_CIPL, PSP_3000, 91, 96) < 0)
        return failExtractPrxs(firmware_files[selected_firmware].cipl_archive, -1);
    vlfGuiSetText(et, "Installing Time Machine modules...");
    if (extractArchive("TM.PKG", "ms0:", ARCHIVE_TM, PSP_3000, 96, 99) < 0)
        return failExtractPrxs("TM.PKG is missing required firmware modules", -1);
    if (selected_usbdevice_path && InstallUsbDevice() < 0)
        return failExtractPrxs("Failed to install usbdevice.prx", -1);
    SetInstallProgress(100);
    return 0;
}

static int ExtractPrxs(int cbFile, SceUID fd)
{
    int psar_pos = 0;
    unsigned int found420 = 0;

    int init_result = pspPSARInit(g_dataPSAR, g_dataOut, g_dataOut2);
    if (init_result < 0)
        return failExtractPrxs("PSAR initialization failed", init_result);
    int position_result = pspPSARSetBufferPosition(0);
    if (position_result < 0)
        return failExtractPrxs("PSAR buffer initialization failed", position_result);

    while (1)
    {
        char name[128];
        int cbExpanded;
        int pos = -1;
        int signcheck;

        int res = pspPSARGetNextFile(g_dataPSAR, cbFile, g_dataOut, g_dataOut2, name, &cbExpanded, &pos, &signcheck);

        if (res < 0) {
            snprintf(firmware_extract_error, sizeof(firmware_extract_error),
                     "PSAR decode failed (result=%d window=%d)", res, psar_pos);
            return -1;
        }
        else if (res == 0) /* no more files */
        {
            break;
        }

        if (pos > 0) {
            int current = pos < cbFile ? pos : cbFile;
            SetInstallProgress(5 + (int)((u64)80 * current / cbFile));
        }

        if (selected_firmware != ARK150_TARGET) {
            int refill_result = preparePsarWindow(g_dataPSAR, PSAR_BUFFER_SIZE,
                                                  SMALL_BUFFER_SIZE, cbFile, pos,
                                                  &psar_pos, fd);
            if (refill_result < 0) {
                snprintf(firmware_extract_error, sizeof(firmware_extract_error),
                         "PSAR buffer refill failed (result=%d position=%d window=%d)",
                         refill_result, pos, psar_pos);
                return -1;
            }
        }

        if (cbExpanded > 0)
        {
            if (selected_firmware == ARK150_TARGET) {
                if (Extract150Entry(name, cbExpanded) < 0)
                    return failExtractPrxs("1.50 PSAR entry extraction failed", cbExpanded);
                scePowerTick(0);
                continue;
            }
            char szDataPath[256];

            int is_401 = strcmp(firmware_files[selected_firmware].version, "4.01") == 0;
            int prefixed_table = is_401 ? PrefixedPsarTableIndex(name) : -1;
            int numeric = is5Dnum(name);
            int direct = isDirectPsarName(name);
            if (is_401 && prefixed_table < 0 && !numeric && !direct)
                return failExtractPrxs("Invalid 4.01 PSAR entry", -1);
            if (numeric || direct || prefixed_table >= 0) {
                int num = prefixed_table >= 0 ? prefixed_table : numeric ? atoi(name) : 0;
                enum PsarEntryType entry;
                if (prefixed_table >= 0)
                    entry = ResolvePrefixedPsarEntry(num, flash_table, flash_table_size, name);
                else if (numeric)
                    entry = ResolvePsarEntry(num, firmware_files[selected_firmware].max_table_id,
                                             flash_table, flash_table_size, name);
                else
                    entry = PSAR_ENTRY_FILE;

                if (entry == PSAR_ENTRY_TABLE) {
                    u32 table_input_header = 0;
                    u32 table_input_tag = 0;
                    if (cbExpanded >= (int)sizeof(table_input_header))
                        memcpy(&table_input_header, g_dataOut2,
                               sizeof(table_input_header));
                    if (cbExpanded >= 0xD4)
                        memcpy(&table_input_tag, g_dataOut2 + 0xD0,
                               sizeof(table_input_tag));
                    int primary_mode =
                        psarTableMode(firmware_files[selected_firmware].version);
                    int alternate_mode = primary_mode == 4 && num == 5 ? 5 : -1;
                    int table_modes_tried = 1;
                    memcpy(flash_table[num], g_dataOut2, cbExpanded);
                    flash_table_size[num] = pspDecryptTable(
                        g_dataOut2, g_dataOut, cbExpanded, primary_mode);
                    if (flash_table_size[num] <= 0 && alternate_mode >= 0) {
                        memcpy(g_dataOut2, flash_table[num], cbExpanded);
                        flash_table_size[num] = pspDecryptTable(
                            g_dataOut2, g_dataOut, cbExpanded, alternate_mode);
                        table_modes_tried++;
                    }
                    if (flash_table_size[num] <= 0 ||
                        flash_table_size[num] > sizeof(flash_table[num])) {
                        u32 table_header = 0;
                        u32 table_tag = 0;
                        if (cbExpanded >= (int)sizeof(table_header))
                            memcpy(&table_header, g_dataOut, sizeof(table_header));
                        if (cbExpanded >= 0xD4)
                            memcpy(&table_tag, g_dataOut + 0xD0, sizeof(table_tag));
                        int prx_result = pspDecryptPRX(g_dataOut, g_dataOut2,
                                                       cbExpanded);
                        if (num == 10 || num == 11) {
                            char table_warning[192];
                            snprintf(table_warning, sizeof(table_warning),
                                     "Table %d decrypt=%d prx=%d size=%d in=%08lX/%08lX out=%08lX/%08lX; skipping %dg table\n",
                                     num, flash_table_size[num], prx_result, cbExpanded,
                                     (unsigned long)table_input_header,
                                     (unsigned long)table_input_tag,
                                     (unsigned long)table_header,
                                     (unsigned long)table_tag, num);
                            if (writeExtractLog(table_warning) < 0) {
                                snprintf(firmware_extract_error,
                                         sizeof(firmware_extract_error),
                                         "Table %d failed; could not log skipped table",
                                         num);
                                return -1;
                            }
                            flash_table_size[num] = 0;
                            continue;
                        }
                        snprintf(firmware_extract_error, sizeof(firmware_extract_error),
                                 "Table %d decrypt=%d prx=%d modes=%d size=%d in=%08lX/%08lX out=%08lX/%08lX",
                                 num, flash_table_size[num], prx_result,
                                 table_modes_tried, cbExpanded,
                                 (unsigned long)table_input_header,
                                 (unsigned long)table_input_tag,
                                 (unsigned long)table_header,
                                 (unsigned long)table_tag);
                        return -1;
                    }
                    memcpy(flash_table[num], g_dataOut2, flash_table_size[num]);
                    continue;
                } else {
                    if (entry == PSAR_ENTRY_FILE) {
                            if (is_401 && (prefixed_table == 1 || prefixed_table == 2) &&
                                strcmp(name, "flash0:/vsh/etc/index.dat") == 0) {
                                if (prefixed_table == 2) {
                                    char index_path[256];
                                    int index_length = snprintf(
                                        index_path, sizeof(index_path),
                                        "%s/vsh/etc/index_02g.dat",
                                        TM_PATH[selected_firmware]);
                                    if (index_length < 0 ||
                                        index_length >= (int)sizeof(index_path))
                                        return failExtractPrxs(
                                            "02g index path is too long", -1);
                                    res = WriteFile(index_path, g_dataOut2,
                                                    cbExpanded);
                                    if (res != cbExpanded) {
                                        return failExtractPrxs(
                                            "Could not save 02g index data",
                                            res);
                                    }
                                } else {
                                    char index_path[256];
                                    int index_length = snprintf(
                                        index_path, sizeof(index_path),
                                        "%s/vsh/etc/index.dat",
                                        TM_PATH[selected_firmware]);
                                    if (index_length < 0 ||
                                        index_length >= (int)sizeof(index_path))
                                        return failExtractPrxs(
                                            "01g index path is too long", -1);
                                    res = WriteFile(index_path, g_dataOut2,
                                                    cbExpanded);
                                    if (res != cbExpanded) {
                                        return failExtractPrxs(
                                            "Could not save 01g index data",
                                            res);
                                    }
                                }
                                continue;
                            }
                            if (strncmp(name, "flash0", 6) == 0) {
                                if (isM33Early03g(selected_firmware) &&
                                    strcmp(name, "flash0:/vsh/etc/version.txt") == 0) {
                                    char expected[32];
                                    int length = snprintf(expected, sizeof(expected), "release:%s:",
                                                          firmware_files[selected_firmware].version);
                                    if (length < 0 || (size_t)length >= sizeof(expected) ||
                                        cbExpanded < length || memcmp(g_dataOut2, expected, length) != 0)
                                        return failExtractPrxs("Incorrect PSAR firmware version", -1);
                                }
								int path_length = snprintf(szDataPath, sizeof(szDataPath), "%s/%s", TM_PATH[selected_firmware], name + 8);
                                if (path_length < 0 || path_length >= sizeof(szDataPath))
                                    return failExtractPrxs("Firmware path is too long", -1);

                                res = WriteFile(szDataPath, g_dataOut2, cbExpanded);
                                if (res != cbExpanded) {
                                    snprintf(firmware_extract_error,
                                             sizeof(firmware_extract_error),
                                             "Firmware file write failed (%.40s result=%d expected=%d)",
                                             szDataPath, res, cbExpanded);
                                    return -1;
                                }
                                if (isM33Early03g(selected_firmware)) {
                                    if (strcmp(name, "flash0:/vsh/etc/version.txt") == 0)
                                        found420 |= 1;
                                    else if (strcmp(name, "flash0:/vsh/etc/index_03g.dat") == 0)
                                        found420 |= 2;
                                    else if (strcmp(name, "flash0:/kd/loadexec_03g.prx") == 0)
                                        found420 |= 4;
                                }
								char *filename = strrchr(name, '/');
								if(filename) {
									filename++;
                                    const char *reboot_suffix = loadexecRebootSuffix(
                                        filename, firmware_files[selected_firmware].version);
								    if(reboot_suffix) {
                                        int old_firmware = firmware_files[selected_firmware].needs_reboot;
                                        int decrypted_size = old_firmware ?
                                            getReboot(g_dataOut2, g_dataOut, cbExpanded, SMALL_BUFFER_SIZE, 1) :
                                            pspDecryptPRX(g_dataOut2, g_dataOut, cbExpanded);
										if (decrypted_size > 0) {
                                           char rebootpath[256];
                                           snprintf(rebootpath,sizeof(rebootpath),"%s/reboot_%s.bin",TM_PATH[selected_firmware],reboot_suffix);
                                           char *ext = strstr(rebootpath, ".prx");
                                           if (ext)
                                               strcpy(ext, ".bin");
                                           res = WriteFile(rebootpath, old_firmware ? g_dataOut2 : g_dataOut, decrypted_size);
                                           if (res != decrypted_size) {
                                               snprintf(firmware_extract_error,
                                                        sizeof(firmware_extract_error),
                                                        "Reboot file write failed (%.40s result=%d expected=%d)",
                                                        rebootpath, res, decrypted_size);
                                               return -1;
                                           }
                                           if (old_firmware)
                                               target_reboot_extracted = 1;
                                       }
                                       else if (old_firmware) {
                                           const char *detail = GetRebootError();
                                           snprintf(firmware_extract_error,
                                                    sizeof(firmware_extract_error),
                                                    "%s: %s", filename,
                                                    detail && detail[0] ? detail :
                                                    "reboot extraction failed");
                                           return -1;
                                       }
                                   }
								}
                            }
                            else if (strstr(name, "ipl") == name)
                            {
                                // The Testing Tool IPL is not used by this reboot-based target.
                                if (selected_firmware == TARGET_660TT_ARK ||
                                    isM33Early03g(selected_firmware))
                                    continue;
                                // The 5.70 PSP-4000 IPL is stored under the 05g name
                                char *model_tag = strstr(name, "05g");
                                if (selected_firmware == TARGET_570_M33 &&
                                    model_tag && kuKernelGetModel() == PSP_4000)
                                    memcpy(model_tag, "04g", 3);

                                int is1g = iplModelMatches(
                                    name, firmware_files[selected_firmware].version, 1);
                                int is2g = iplModelMatches(
                                    name, firmware_files[selected_firmware].version, 2);

                                if (is1g || is2g)
                                {
                                    if (is2g)
                                    {
                                        cbExpanded = unwrapIpl(g_dataOut2, g_dataOut,
                                                               cbExpanded, SMALL_BUFFER_SIZE);
                                        if (cbExpanded <= 0 || cbExpanded > SMALL_BUFFER_SIZE)
                                            return failExtractPrxs("02g IPL PRX decrypt failed",
                                                                   cbExpanded);
                                    }

                                    if (is2g)
                                    {
										char path[256];
										snprintf(path,  sizeof(path), "%s/ipl_02g.bin", TM_PATH[selected_firmware]);
                                        res = WriteFile(path, g_dataOut2, cbExpanded);
                                        if (res != cbExpanded)
                                            return failExtractPrxs("02g IPL write failed", res);
                                    }
                                    else
                                    {
										char path[256];
										snprintf(path, sizeof(path), "%s/ipl_01g.bin", TM_PATH[selected_firmware]);
                                        res = WriteFile(path, g_dataOut2, cbExpanded);
                                        if (res != cbExpanded)
                                            return failExtractPrxs("01g IPL write failed", res);
                                    }

                                    int cb1 = pspDecryptIPL1(g_dataOut2, g_dataOut, cbExpanded);
                                    if (cb1 <= 0 || cb1 > SMALL_BUFFER_SIZE)
                                        return failExtractPrxs("IPL stage 1 decrypt failed", cb1);
                                    int cb2 = pspLinearizeIPL2(g_dataOut, g_dataOut2, cb1);
                                    if (cb2 <= 0 || cb2 > SMALL_BUFFER_SIZE)
                                        return failExtractPrxs("IPL stage 2 linearization failed", cb2);

                                    sceKernelDcacheWritebackAll();

                                    if (is2g)
                                    {
										char path[256];
										snprintf(path, sizeof(path), "%s/nandipl_02g.bin", TM_PATH[selected_firmware]);
                                        res = WriteFile(path, g_dataOut2, cb2);
                                        if (res != cb2)
                                            return failExtractPrxs("02g NAND IPL write failed", res);
                                    }
                                    else
                                    {
										char path[256];
										snprintf(path, sizeof(path), "%s/nandipl_01g.bin", TM_PATH[selected_firmware] );
                                        res = WriteFile(path, g_dataOut2, cb2);
                                        if (res != cb2)
                                            return failExtractPrxs("01g NAND IPL write failed", res);
                                    }
                                }
                                else
                                {
                                    cbExpanded = unwrapIpl(g_dataOut2, g_dataOut,
                                                           cbExpanded, SMALL_BUFFER_SIZE);
                                    if (cbExpanded <= 0 || cbExpanded > SMALL_BUFFER_SIZE)
                                        return failExtractPrxs("IPL PRX decrypt failed", cbExpanded);

                                    char iplpath[256];
                                    char* iplname = strstr(name, "ipl_");
                                    if (!iplname)
                                        return failExtractPrxs("Invalid IPL filename", -1);
                                    sprintf(iplpath, "%s/%s", TM_PATH[selected_firmware], iplname);

                                    char* ext = strstr(iplpath, ".ipl");
                                    if (ext) strcpy(ext, ".bin");

                                    res = WriteFile(iplpath, g_dataOut2, cbExpanded);
                                    if (res != cbExpanded)
                                        return failExtractPrxs("IPL write failed", res);
                                }
                            }
                    } else {
                        if (prefixed_table >= 0)
                            return failExtractPrxs("Could not resolve firmware entry", prefixed_table);
                        if (num >= 10 && num <= 12 &&
                            firmware_files[selected_firmware].max_table_id == 9)
                            return failExtractPrxs("Could not resolve firmware entry", num);
                        continue;
                    }
                }
            }
        }

        scePowerTick(0);

    }

    if (isM33Early03g(selected_firmware) && found420 != 7)
        return failExtractPrxs("PSAR is missing required firmware files", -1);
    return 0;
}


void createFolders(char *firmware) {


	static char *paths[] = {
		"/codepage",
		"/data",
		"/data/cert",
		"/dic",
		"/font",
		"/gps",
		"/kd",
		"/kd/resource",
		"/net",
		"/net/http",
		"/vsh",
		"/vsh/module",
		"/vsh/resource",
		"/vsh/etc",
		"/vsh/theme",
		"/vsh/theme",
		"/registry"
	};


	static char fullpath[128];

	sceIoMkdir("ms0:/TM", 0777);
	if (selected_firmware == ARK150_TARGET)
		sceIoMkdir(TM_PATH[TARGET_DCARK], 0777);
	sceIoMkdir(TM_PATH[selected_firmware], 0777);

	for ( int i = 0; i < sizeof(paths)/sizeof(paths[0]); i++) {
		snprintf(fullpath, sizeof(fullpath), "%s%s", TM_PATH[selected_firmware], paths[i]);
		sceIoMkdir(fullpath, 0777);
	}


}


const char *CheckFirmwareInputs(void)
{
    static char message[96];
    char path[64];
    int is_go = kuKernelGetModel() == PSP_GO;
    if (isM33Early03g(selected_firmware)) {
        int is_psar;
        SceUID fd = openFirmware420(&is_psar);
        if (fd >= 0) {
            if (sceIoClose(fd) >= 0)
                return NULL;
            return "Could not close the firmware file.";
        }
        if (fd != (int)SCE_ERROR_ERRNO_ENOENT) {
            snprintf(message, sizeof(message), "Could not open %s firmware (0x%08X).",
                     firmware_files[selected_firmware].version, (unsigned int)fd);
            return message;
        }
        return selected_firmware == TARGET_421_M33 ?
               "Place 421.PSAR or 421.ZIP at the root of ms0:." :
               "Place 420.PSAR or 420.ZIP at the root of ms0:.";
    }
    const char *name = selected_firmware == ARK150_TARGET ?
                       "150.PBP" : firmware_files[selected_firmware].updater;
    const char *go_name = selected_firmware == ARK150_TARGET ?
                          name : firmware_files[selected_firmware].go_updater;
    SceUID fd = openFirmwareUpdater(name, go_name, is_go,
                                    selected_firmware != TARGET_570_M33,
                                    path, sizeof(path));
    if (fd >= 0) {
        sceIoClose(fd);
        return NULL;
    }
    snprintf(message, sizeof(message), "Place %s at the root of %s.",
             is_go ? go_name : name, is_go ? "ms0: or ef0:" : "ms0:");
    return message;
}

int ExtractFirmware(void)
{
    StartInstallProgress("Extracting firmware please wait...");
	memset(flash_table, 0, sizeof(flash_table));
    memset(flash_table_size, 0, sizeof(flash_table_size));
    target_reboot_extracted = 0;
	firmware_extract_error[0] = '\0';
	extract_log_initialized = 0;

    int is150 = selected_firmware == ARK150_TARGET;
    int model = kuKernelGetModel();
    if (!targetSupportsModel(selected_firmware, model))
        return failExtractPrxs(unsupportedModelMessage(selected_firmware), model);
    if (isM33Early03g(selected_firmware)) {
        int is_psar;
        SceUID input = openFirmware420(&is_psar);
        if (input < 0)
            return failExtractPrxs("Could not open firmware PSAR or ZIP", input);
        int close_result = sceIoClose(input);
        if (close_result < 0)
            return failExtractPrxs("Could not close firmware", close_result);
        if (!is_psar)
            return ExtractFirmware420();
    }
    int out_size = is150 ? 4 * 1024 * 1024 : SMALL_BUFFER_SIZE;
    if (is150 && model != PSP_1000) {
        vlfGuiMessageDialog("ARK-150 requires a PSP-1000.", 1);
        return -1;
    }
    g_dataOut = malloc64(out_size);
    g_dataOut2 = malloc64(out_size);

    PSAR_BUFFER_SIZE = is150 ? PSAR_SIZE_150 : (8*1024*1024);
    g_dataPSAR = malloc64(PSAR_BUFFER_SIZE);
    if (!g_dataOut || !g_dataOut2 || !g_dataPSAR) {
        vlfGuiMessageDialog("Not enough memory to extract firmware.", 1);
        return -1;
    }

    if (is150) {
        static const u8 expected_md5[16] = {
            0xf5, 0x65, 0x54, 0xe2, 0xbe, 0x35, 0x64, 0x5a,
            0x76, 0x0b, 0x18, 0xed, 0x65, 0x05, 0xc4, 0xcc
        };
        u8 md5[16];
        SceUID fd = sceIoOpen("ms0:/150.PBP", PSP_O_RDONLY, 0);
        if (fd < 0) {
            vlfGuiMessageDialog("Place 150.PBP at the root of ms0:.", 1);
            return -1;
        }
        int valid = sceIoLseek32(fd, 0x393B81, PSP_SEEK_SET) == 0x393B81 &&
                    sceIoRead(fd, g_dataPSAR, PSAR_SIZE_150) == PSAR_SIZE_150;
        sceIoClose(fd);
        if (!valid || sceKernelUtilsMd5Digest(g_dataPSAR, PSAR_SIZE_150, md5) < 0 ||
            memcmp(md5, expected_md5, sizeof(md5)) != 0) {
            vlfGuiMessageDialog("Invalid or corrupted 150.PBP.", 1);
            return -1;
        }
        if (Check150Files(g_dataOut, out_size) < 0)
            return -1;
        createFolders(NULL);
        SetInstallProgress(5);
        if (ExtractPrxs(PSAR_SIZE_150, -1) < 0) {
            vlfGuiMessageDialog("Failed to extract 1.50 firmware.", 1);
            return -1;
        }
        SetInstallProgress(85);
        vlfGuiSetText(et, "Installing ARK-150...");
        if (Install150Files(g_dataPSAR, PSAR_BUFFER_SIZE, g_dataOut, g_dataOut2, out_size) < 0)
            return -1;
        SetInstallProgress(100);
        return 0;
    }

	
    const char *updater = isM33Early03g(selected_firmware) ?
                          (selected_firmware == TARGET_421_M33 ? "421.PSAR" : "420.PSAR") :
                          model == PSP_GO ? firmware_files[selected_firmware].go_updater :
                                            firmware_files[selected_firmware].updater;
    char pbp_path[64], message[128];
    SceUID fd = openFirmwareUpdater(isM33Early03g(selected_firmware) ? updater :
                                    firmware_files[selected_firmware].updater,
                                    isM33Early03g(selected_firmware) ? updater :
                                    firmware_files[selected_firmware].go_updater,
                                    model == PSP_GO, selected_firmware != TARGET_570_M33,
                                    pbp_path, sizeof(pbp_path));
	if(fd < 0) {
        snprintf(message, sizeof(message), "Place %s at the root of %s.",
                 updater, model == PSP_GO ? "ms0: or ef0:" : "ms0:");
		vlfGuiMessageDialog(message, 1);
        return -1;
	}
    updater = pbp_path + 5;

    unsigned char header[40];
    SceOff file_size = sceIoLseek(fd, 0, PSP_SEEK_END);
    int valid = file_size > 0 && file_size <= 0x7fffffff &&
        sceIoLseek(fd, 0, PSP_SEEK_SET) == 0 &&
        sceIoRead(fd, header, sizeof(header)) == sizeof(header);
    if (valid && isM33Early03g(selected_firmware))
        valid = validateFirmware420Psar(fd, file_size) == 0;
    int raw_psar = valid && memcmp(header, "PSAR", 4) == 0;
    valid = valid && (raw_psar || memcmp(header, "\0PBP", 4) == 0);
    u32 sfo_start = valid && !raw_psar ? updaterWord(header + 8) : 0;
    u32 sfo_end = valid && !raw_psar ? updaterWord(header + 12) : 0;
    u32 psar_start = valid && !raw_psar ? updaterWord(header + 36) : 0;
    if (raw_psar) {
        valid = file_size >= PSAR_BUFFER_SIZE;
    } else {
        valid = valid && sfo_start >= sizeof(header) && sfo_end >= sfo_start &&
            sfo_end - sfo_start <= 65536 && psar_start >= sfo_end &&
            psar_start <= file_size && file_size - psar_start >= PSAR_BUFFER_SIZE &&
            sceIoLseek(fd, sfo_start, PSP_SEEK_SET) == sfo_start &&
            sceIoRead(fd, g_dataOut, sfo_end - sfo_start) == sfo_end - sfo_start &&
            (isTestingToolTarget(selected_firmware) ?
                validateTestingToolUpdaterSfo(g_dataOut, sfo_end - sfo_start,
                                              firmware_files[selected_firmware].version) :
                validateUpdaterSfo(g_dataOut, sfo_end - sfo_start,
                                   firmware_files[selected_firmware].version, model == PSP_GO)) == 0;
    }
    if (!valid || sceIoLseek(fd, psar_start, PSP_SEEK_SET) != psar_start ||
        sceIoRead(fd, g_dataPSAR, PSAR_BUFFER_SIZE) != PSAR_BUFFER_SIZE) {
        sceIoClose(fd);
        snprintf(message, sizeof(message), "Invalid or incorrect %s.", updater);
        vlfGuiMessageDialog(message, 1);
        return -1;
    }

    createFolders(NULL);
    char log_start[128];
    snprintf(log_start, sizeof(log_start), "Starting %s firmware extraction.\n",
             firmware_files[selected_firmware].version);
    int log_result = writeExtractLog(log_start);
    if (log_result < 0) {
        snprintf(firmware_extract_error, sizeof(firmware_extract_error),
                 "Could not initialize extract.log (error=%d)", log_result);
        sceIoClose(fd);
        return -1;
    }
    sceKernelDelayThread(10000);
    SetInstallProgress(5);
    if (ExtractPrxs((int)(file_size - psar_start), fd) < 0) {
        sceIoClose(fd);
        if (!firmware_extract_error[0])
            snprintf(firmware_extract_error, sizeof(firmware_extract_error),
                     "Firmware file extraction failed (no stage detail)");
        char log_error[224];
        snprintf(log_error, sizeof(log_error), "%s\n", firmware_extract_error);
        writeExtractLog(log_error);
        return -1;
    }
    int close_result = sceIoClose(fd);
    if (isM33Early03g(selected_firmware) && close_result < 0)
        return failExtractPrxs("Could not close firmware PSAR", close_result);
    log_result = writeExtractLog("Firmware files extracted successfully.\n");
    if (isM33Early03g(selected_firmware) && log_result < 0)
        return failExtractPrxs("Could not write firmware extract.log", log_result);
    if (firmware_files[selected_firmware].needs_reboot) {
        char reboot[128];
        SceIoStat stat;
        snprintf(reboot, sizeof(reboot), "%s/reboot_%02dg.bin",
                 TM_PATH[selected_firmware], model + 1);
        if (!target_reboot_extracted || sceIoGetstat(reboot, &stat) < 0 ||
            stat.st_size <= 0 || stat.st_size > 0x20000) {
            vlfGuiMessageDialog("The updater is missing this model's reboot code.", 1);
            return -1;
        }
    }
    SetInstallProgress(85);
    const char *cfw_archive = firmware_files[selected_firmware].archive;
    int chdir_result = sceIoChdir(boot_path);
    if (isM33Early03g(selected_firmware) && chdir_result < 0)
        return failExtractPrxs("Could not enter installer directory", chdir_result);
    if (cfw_archive) {
		static char extractText[32];
		snprintf(extractText, sizeof(extractText), "Extracting %s", cfw_archive);
		vlfGuiSetText(et, extractText);
		enum ArchiveType archive_type = selected_firmware == TARGET_421_M33 ?
		                                ARCHIVE_CFW_421 :
		                                selected_firmware == TARGET_420_M33 ? ARCHIVE_CFW_420 :
		                                selected_firmware == TARGET_660TT_ARK ?
		                                ARCHIVE_ARK :
		                                selected_firmware == TARGET_401_M33 ||
		                                selected_firmware == TARGET_401TT_M33 ?
		                                ARCHIVE_CFW_401 : ARCHIVE_CFW;
		if (extractArchive(cfw_archive, TM_PATH[selected_firmware], archive_type, model, 85, 91) < 0) {
			vlfGuiMessageDialog("Failed to extract the CFW package.", 1);
			return -1;
    }
	}
    const char *cipl_archive = firmware_files[selected_firmware].cipl_archive;
    if (cipl_archive) {
        vlfGuiSetText(et, "Installing Memory Stick IPL...");
        if (extractArchive(cipl_archive, TM_PATH[selected_firmware], ARCHIVE_CIPL, model, 91, 96) < 0) {
            snprintf(firmware_extract_error, sizeof(firmware_extract_error),
                     "%s missing required IPL files or extraction failed", cipl_archive);
            return -1;
        }
    }
    vlfGuiSetText(et, "Installing Time Machine modules...");
    if (extractArchive("TM.PKG", "ms0:", ARCHIVE_TM, model, cipl_archive ? 96 : 91, 99) < 0) {
        vlfGuiMessageDialog("TM.PKG is missing required modules or could not be extracted.", 1);
        return -1;
    }
    if (selected_usbdevice_path && InstallUsbDevice() < 0) {
        vlfGuiMessageDialog("Failed to install usbdevice.prx.", 1);
        return -1;
    }
    SetInstallProgress(100);
    return 0;
}

