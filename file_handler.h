/*
 * file_handler.h
 * Header for file utility functions:
 *   - File reading into memory
 *   - File existence checks
 *   - File analysis / statistics
 *   - Path manipulation helpers
 */

#ifndef FILE_HANDLER_H
#define FILE_HANDLER_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PATH_LEN 512

/* -----------------------------------------------------------------------
 * FileAnalysis
 * Holds all statistics gathered during the file analysis phase.
 * --------------------------------------------------------------------- */
typedef struct {
    char          file_name[MAX_PATH_LEN];
    unsigned long file_size_bytes;
    unsigned long total_characters;
    int           unique_characters;
    unsigned long freq[256];           /* Frequency of each ASCII char    */
    unsigned char most_frequent_char;  /* Character that appears most     */
    unsigned long most_frequent_count; /* How many times it appears       */
    double        estimated_compression; /* Rough Shannon entropy estimate */
} FileAnalysis;

/* ---- Function prototypes ---- */

/* Read an entire file into a heap-allocated buffer. Caller must free(). */
int   read_file_into_buffer(const char     *path,
                             unsigned char **buffer,
                             unsigned long  *length);

/* Check if a file exists and is readable */
int   file_exists(const char *path);

/* Get the size of a file in bytes */
long  get_file_size(const char *path);

/* Perform full analysis of a file; populate FileAnalysis struct */
int   analyze_file(const char *path, FileAnalysis *analysis);

/* Display a formatted file analysis report */
void  display_file_analysis(const FileAnalysis *analysis);

/* Build the default output path: appends COMPRESS_EXT to src_path */
void  build_compressed_path(const char *src_path, char *dst_path,
                             int dst_len);

/* Build the default decompressed output path */
void  build_decompressed_path(const char *src_path, char *dst_path,
                               int dst_len);

/* Validate that a file has the .txt extension */
int   is_txt_file(const char *path);

/* Validate that a file has the .huf extension */
int   is_huf_file(const char *path);

/* Strip directory from path, return pointer to filename portion */
const char *get_filename(const char *path);

#endif /* FILE_HANDLER_H */