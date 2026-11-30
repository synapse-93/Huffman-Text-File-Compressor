/*
 * file_handler.c
 * Implementation of all file utility functions.
 */

#include "file_handler.h"
#include "huffman.h"      /* For MAX_CHARS, COMPRESS_EXT */
#include "compression.h"  /* For COMPRESS_EXT            */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>         /* log2() for entropy          */

/* =========================================================================
 *  FILE I/O UTILITIES
 * ========================================================================= */

/* -------------------------------------------------------------------------
 * read_file_into_buffer
 * Open the file, determine its size, allocate exactly that many bytes,
 * read all content, null-terminate as a convenience (not counted in length).
 * Returns 1 on success, 0 on failure.
 * ------------------------------------------------------------------------- */
int read_file_into_buffer(const char     *path,
                           unsigned char **buffer,
                           unsigned long  *length)
{
    FILE  *f;
    long   size;
    size_t bytes_read;

    *buffer = NULL;
    *length = 0;

    f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "[ERROR] Cannot open file: %s\n", path);
        return 0;
    }

    /* Determine file size */
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if (size <= 0) {
        fprintf(stderr, "[ERROR] File is empty or unreadable: %s\n", path);
        fclose(f);
        return 0;
    }

    /* Allocate buffer (+1 for safety null-terminator) */
    *buffer = (unsigned char *)malloc((size_t)size + 1);
    if (!*buffer) {
        fprintf(stderr, "[ERROR] Memory allocation failed (%ld bytes).\n", size);
        fclose(f);
        return 0;
    }

    bytes_read = fread(*buffer, 1, (size_t)size, f);
    fclose(f);

    if ((long)bytes_read != size) {
        fprintf(stderr, "[ERROR] Partial read: expected %ld, got %zu bytes.\n",
                size, bytes_read);
        free(*buffer);
        *buffer = NULL;
        return 0;
    }

    (*buffer)[size] = '\0'; /* Null-terminate */
    *length = (unsigned long)size;
    return 1;
}

/* -------------------------------------------------------------------------
 * file_exists
 * Returns 1 if the file can be opened for reading, 0 otherwise.
 * ------------------------------------------------------------------------- */
int file_exists(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

/* -------------------------------------------------------------------------
 * get_file_size
 * Returns the file size in bytes, or -1 on error.
 * ------------------------------------------------------------------------- */
long get_file_size(const char *path)
{
    FILE *f;
    long  size;

    f = fopen(path, "rb");
    if (!f) return -1;

    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fclose(f);
    return size;
}

/* =========================================================================
 *  FILE ANALYSIS
 * ========================================================================= */

/* -------------------------------------------------------------------------
 * analyze_file
 * Read the file, compute frequency table, find most-frequent character,
 * estimate Shannon entropy (which correlates with compression potential).
 * Returns 1 on success, 0 on failure.
 * ------------------------------------------------------------------------- */
int analyze_file(const char *path, FileAnalysis *analysis)
{
    unsigned char *data    = NULL;
    unsigned long  data_len = 0;
    unsigned long  i;
    int            j;
    double         entropy = 0.0;
    double         p;

    if (!path || !analysis) return 0;

    memset(analysis, 0, sizeof(FileAnalysis));

    /* Copy file name */
    strncpy(analysis->file_name, path, MAX_PATH_LEN - 1);
    analysis->file_name[MAX_PATH_LEN - 1] = '\0';

    /* Read file */
    if (!read_file_into_buffer(path, &data, &data_len)) {
        return 0;
    }

    analysis->file_size_bytes  = data_len;
    analysis->total_characters = data_len;

    /* Count frequencies */
    for (i = 0; i < data_len; i++) {
        analysis->freq[(int)data[i]]++;
    }

    /* Find unique chars, most frequent char, and compute entropy */
    analysis->unique_characters  = 0;
    analysis->most_frequent_char  = 0;
    analysis->most_frequent_count = 0;

    for (j = 0; j < 256; j++) {
        if (analysis->freq[j] > 0) {
            analysis->unique_characters++;

            if (analysis->freq[j] > analysis->most_frequent_count) {
                analysis->most_frequent_count = analysis->freq[j];
                analysis->most_frequent_char  = (unsigned char)j;
            }

            /* Shannon entropy: -sum(p * log2(p)) */
            p = (double)analysis->freq[j] / (double)data_len;
            entropy -= p * log2(p);
        }
    }

    /*
     * Estimated compression efficiency:
     * Uncompressed ASCII = 8 bits/char.
     * Huffman approaches entropy bits/char.
     * Estimated saving = (8 - entropy) / 8 * 100 %
     * Clamp to [0, 100].
     */
    if (entropy < 8.0) {
        analysis->estimated_compression = (8.0 - entropy) / 8.0 * 100.0;
    } else {
        analysis->estimated_compression = 0.0;
    }

    free(data);
    return 1;
}

/* -------------------------------------------------------------------------
 * display_file_analysis
 * Print a structured analysis report to stdout.
 * ------------------------------------------------------------------------- */
void display_file_analysis(const FileAnalysis *analysis)
{
    int j;
    int printed = 0;
    unsigned char ch;

    if (!analysis) return;

    printf("\n");
    printf("  +=======================================================+\n");
    printf("  |               FILE ANALYSIS REPORT                   |\n");
    printf("  +=======================================================+\n");
    printf("  |  File Name      : %-35s|\n", analysis->file_name);
    printf("  |  File Size      : %-8lu bytes                      |\n",
           analysis->file_size_bytes);
    printf("  |  Total Chars    : %-8lu                             |\n",
           analysis->total_characters);
    printf("  |  Unique Chars   : %-8d                             |\n",
           analysis->unique_characters);
    printf("  +-------------------------------------------------------+\n");

    /* Most frequent character */
    ch = analysis->most_frequent_char;
    if (ch == ' ')       printf("  |  Most Frequent  : SPC  (count: %-6lu)                |\n",
                                analysis->most_frequent_count);
    else if (ch == '\n') printf("  |  Most Frequent  : \\n   (count: %-6lu)                |\n",
                                analysis->most_frequent_count);
    else if (ch >= 32 && ch < 127)
                         printf("  |  Most Frequent  : '%c'  (count: %-6lu)                |\n",
                                ch, analysis->most_frequent_count);
    else                 printf("  |  Most Frequent  : 0x%02X (count: %-6lu)               |\n",
                                (int)ch, analysis->most_frequent_count);

    printf("  |  Est. Compression Gain : %5.1f%%                       |\n",
           analysis->estimated_compression);
    printf("  +=======================================================+\n");

    /* Character frequency table */
    printf("\n  Character Frequency Table:\n");
    printf("  +-------+--------+------------------------------------------+\n");
    printf("  | Char  |  Count | Frequency Bar                            |\n");
    printf("  +-------+--------+------------------------------------------+\n");

    for (j = 0; j < 256; j++) {
        if (analysis->freq[j] == 0) continue;

        /* Bar length proportional to frequency, max 38 chars */
        int bar_len = (int)((double)analysis->freq[j] /
                            (double)analysis->most_frequent_count * 38.0);
        if (bar_len < 1) bar_len = 1;

        char bar[42];
        memset(bar, '#', (size_t)bar_len);
        bar[bar_len] = '\0';

        unsigned char c = (unsigned char)j;
        if (c == ' ')       printf("  | SPC   | %-6lu | %-38s |\n",
                                    analysis->freq[j], bar);
        else if (c == '\n') printf("  | \\n    | %-6lu | %-38s |\n",
                                    analysis->freq[j], bar);
        else if (c == '\t') printf("  | \\t    | %-6lu | %-38s |\n",
                                    analysis->freq[j], bar);
        else if (c >= 32 && c < 127)
                            printf("  | '%c'   | %-6lu | %-38s |\n",
                                    c, analysis->freq[j], bar);
        else                printf("  | 0x%02X  | %-6lu | %-38s |\n",
                                    j, analysis->freq[j], bar);
        printed++;
    }

    if (printed == 0) {
        printf("  | (no printable characters found)                         |\n");
    }

    printf("  +-------+--------+------------------------------------------+\n");
}

/* =========================================================================
 *  PATH UTILITIES
 * ========================================================================= */

/* -------------------------------------------------------------------------
 * build_compressed_path
 * dst_path = src_path + ".huf"
 * Example: "hello.txt" -> "hello.txt.huf"
 * ------------------------------------------------------------------------- */
void build_compressed_path(const char *src_path, char *dst_path, int dst_len)
{
    snprintf(dst_path, dst_len, "%s%s", src_path, COMPRESS_EXT);
}

/* -------------------------------------------------------------------------
 * build_decompressed_path
 * If src ends with ".huf", strip it and add "_decompressed.txt".
 * Otherwise just append "_decompressed.txt".
 * Example: "hello.txt.huf" -> "hello.txt_decompressed.txt"
 * ------------------------------------------------------------------------- */
void build_decompressed_path(const char *src_path, char *dst_path, int dst_len)
{
    size_t src_len    = strlen(src_path);
    size_t ext_len    = strlen(COMPRESS_EXT);
    char   base[MAX_PATH_LEN];

    if (src_len > ext_len &&
        strcmp(src_path + src_len - ext_len, COMPRESS_EXT) == 0)
    {
        /* Strip the .huf extension */
        size_t base_len = src_len - ext_len;
        if (base_len >= MAX_PATH_LEN) base_len = MAX_PATH_LEN - 1;
        strncpy(base, src_path, base_len);
        base[base_len] = '\0';
    } else {
        strncpy(base, src_path, MAX_PATH_LEN - 1);
        base[MAX_PATH_LEN - 1] = '\0';
    }

    snprintf(dst_path, dst_len, "%s_decompressed.txt", base);
}

/* -------------------------------------------------------------------------
 * is_txt_file
 * Returns 1 if path ends with ".txt" (case-sensitive), 0 otherwise.
 * ------------------------------------------------------------------------- */
int is_txt_file(const char *path)
{
    size_t len = strlen(path);
    if (len < 4) return 0;
    return strcmp(path + len - 4, ".txt") == 0;
}

/* -------------------------------------------------------------------------
 * is_huf_file
 * Returns 1 if path ends with ".huf", 0 otherwise.
 * ------------------------------------------------------------------------- */
int is_huf_file(const char *path)
{
    size_t len    = strlen(path);
    size_t extlen = strlen(COMPRESS_EXT);
    if (len < extlen) return 0;
    return strcmp(path + len - extlen, COMPRESS_EXT) == 0;
}

/* -------------------------------------------------------------------------
 * get_filename
 * Return pointer to the filename part of the path.
 * ------------------------------------------------------------------------- */
const char *get_filename(const char *path)
{
    const char *base;
    base = strrchr(path, '/');
    if (!base) base = strrchr(path, '\\');
    if (!base) return path;
    return base + 1;
}