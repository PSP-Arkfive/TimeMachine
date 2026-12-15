#ifndef TM_PSAR_TABLE_H
#define TM_PSAR_TABLE_H

#include <string.h>

#define PSAR_MODEL_TABLE_COUNT 11
#define PSAR_MODEL_TABLE_SIZE 0x4000

enum PsarEntryType {
    PSAR_ENTRY_UNMAPPED,
    PSAR_ENTRY_TABLE,
    PSAR_ENTRY_FILE
};

static int FindTablePath(const char *table, int table_size, const char *number, char *out,
                         int prefixed)
{
    int i, j, k;
    for (i = 0; i < table_size - 5; i++) {
        if (prefixed && ((i > 0 && table[i - 1] != '\n') || table[i + 5] != '|'))
            continue;
        if (strncmp(number, table + i, 5) == 0) {
            for (j = 0, k = 0; i + j + 6 < table_size && k < 126; j++, k++) {
                if (table[i + j + 6] < 0x20) {
                    out[k] = 0;
                    break;
                }

                if (table[i + 5] == '|' && j == 6 &&
                    table_size - (i + 6) >= 5 &&
                    strncmp(table + i + 6, "flash", 5) == 0) {
                    out[6] = ':';
                    out[7] = '/';
                    k++;
                } else if (table[i + 5] == '|' && j == 3 &&
                           table_size - (i + 6) >= 3 &&
                           strncmp(table + i + 6, "ipl", 3) == 0) {
                    out[3] = ':';
                    out[4] = '/';
                    k++;
                } else {
                    out[k] = table[i + j + 6];
                }
            }
            return i + j + 6 < table_size && k < 126;
        }
    }
    return 0;
}

static enum PsarEntryType ResolvePsarEntry(
    int number, int max_table_id,
    char tables[][PSAR_MODEL_TABLE_SIZE], const int *table_sizes, char *name)
{
    if (number >= 1 && number <= max_table_id)
        return PSAR_ENTRY_TABLE;
    if (number < 1)
        return PSAR_ENTRY_UNMAPPED;

    for (int i = 1; i <= PSAR_MODEL_TABLE_COUNT; i++) {
        if (table_sizes[i] > 0 && FindTablePath(tables[i], table_sizes[i], name, name, 0))
            return PSAR_ENTRY_FILE;
    }
    return PSAR_ENTRY_UNMAPPED;
}

static int PrefixedPsarTableIndex(const char *name)
{
    int table;
    if (strncmp(name, "com:", 4) == 0)
        table = 0;
    else if (strncmp(name, "01g:", 4) == 0)
        table = 1;
    else if (strncmp(name, "02g:", 4) == 0)
        table = 2;
    else
        return -1;

    if (strlen(name) != 9)
        return -1;
    for (int i = 4; i < 9; i++) {
        if (name[i] < '0' || name[i] > '9')
            return -1;
    }
    return table;
}

static enum PsarEntryType ResolvePrefixedPsarEntry(
    int table, char tables[][PSAR_MODEL_TABLE_SIZE], const int *table_sizes, char *name)
{
    if (strcmp(name + 4, "00000") == 0)
        return PSAR_ENTRY_TABLE;
    if (table_sizes[table] > 0 &&
        FindTablePath(tables[table], table_sizes[table], name + 4, name, 1))
        return PSAR_ENTRY_FILE;
    return PSAR_ENTRY_UNMAPPED;
}

#endif
