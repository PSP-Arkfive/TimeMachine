#ifndef TM_EXTRACT_ARCHIVE_H
#define TM_EXTRACT_ARCHIVE_H

enum ArchiveType { ARCHIVE_CFW, ARCHIVE_TM, ARCHIVE_CIPL, ARCHIVE_ARK };

static int arkFileIndex(const char *name)
{
    static const char *const required[] = {
        "kd/ark_systemctrl.prx", "kd/ark_pspcompat.prx", "kd/ark_vshctrl.prx",
        "kd/ark_xmbctrl.prx", "kd/ark_stargate.prx", "kd/ark_inferno.prx",
        "kd/ark_popcorn.prx"
    };
    if (*name == '/')
        name++;
    for (unsigned int i = 0; i < sizeof(required) / sizeof(required[0]); i++) {
        if (strcmp(name, required[i]) == 0)
            return i;
    }
    return -1;
}

#define ARK_REQUIRED_FILE_COUNT 7

static int extractArchive(const char *archive, const char *dest_path,
                          enum ArchiveType type, int model, int progress_start, int progress_end)
{
    unsigned char buf[16 * 1024];
    SceUID fdr = sceIoOpen(archive, PSP_O_RDONLY, 0);
    if (fdr < 0)
        return -1;
    int result = -1, filecount;
    unsigned int found = 0;
    SceOff total = sceIoLseek(fdr, 0, PSP_SEEK_END);
    if (total <= 0 || sceIoLseek(fdr, 0, PSP_SEEK_SET) != 0 ||
        sceIoRead(fdr, &filecount, sizeof(filecount)) != sizeof(filecount) || filecount < 0)
        goto done;
    for (int i = 0; i < filecount; i++) {
        int filesize;
        unsigned char namelen;
        char filename[256], filepath[384];
        if (sceIoRead(fdr, &filesize, sizeof(filesize)) != sizeof(filesize) || filesize < 0 ||
            sceIoRead(fdr, &namelen, sizeof(namelen)) != sizeof(namelen) || namelen == 0 ||
            sceIoRead(fdr, filename, namelen) != namelen || memchr(filename, '\0', namelen))
            goto done;
        filename[namelen] = '\0';
        SceOff position = sceIoLseek(fdr, 0, PSP_SEEK_CUR);
        if (position < 0 || position > total || filesize > total - position)
            goto done;
        int index = type == ARCHIVE_TM ? tmFileIndex(filename) :
                    type == ARCHIVE_CIPL ? ciplFileIndex(filename, model) :
                    type == ARCHIVE_ARK ? arkFileIndex(filename) : -1;
        if (type == ARCHIVE_TM && index < 0) {
            if (sceIoLseek(fdr, filesize, PSP_SEEK_CUR) != position + filesize)
                goto done;
        } else {
            if ((type != ARCHIVE_CFW && filesize == 0) ||
                (index >= 0 && (found & (1U << index))) ||
                strstr(filename, "..") ||
                snprintf(filepath, sizeof(filepath), "%s/%s", dest_path,
                         filename[0] == '/' ? filename + 1 : filename) >= sizeof(filepath))
                goto done;
            SceUID fdw = sceIoOpen(filepath, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
            if (fdw < 0)
                goto done;
            int remaining = filesize;
            while (remaining > 0) {
                int amount = remaining < sizeof(buf) ? remaining : sizeof(buf);
                int read = sceIoRead(fdr, buf, amount);
                if (read <= 0 || sceIoWrite(fdw, buf, read) != read)
                    break;
                remaining -= read;
                scePowerTick(0);
            }
            int close_result = sceIoClose(fdw);
            if (remaining != 0 || close_result < 0)
                goto done;
            if (index >= 0)
                found |= 1U << index;
        }
        position = sceIoLseek(fdr, 0, PSP_SEEK_CUR);
        if (position < 0)
            goto done;
        SetInstallProgress(progress_start + (int)((progress_end - progress_start) * position / total));
    }
    if (type == ARCHIVE_CFW ||
        (type == ARCHIVE_TM && found == (1U << TM_PSP_FILE_COUNT) - 1) ||
        (type == ARCHIVE_CIPL && found == (1U << CIPL_REQUIRED_FILE_COUNT) - 1) ||
        (type == ARCHIVE_ARK && found == (1U << ARK_REQUIRED_FILE_COUNT) - 1))
        result = 0;
done:
    sceIoClose(fdr);
    return result;
}

#endif
