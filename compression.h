/*
 * compression.h
 * Header for the compression and decompression modules.
 * Defines the compressed-file header structure and function prototypes.
 */

#ifndef COMPRESSION_H
#define COMPRESSION_H

#include "huffman.h"

/*
 * COMPRESSED FILE FORMAT
 * -----------------------------------------------
 * [CompressedHeader]       - fixed-size metadata
 * [freq table raw bytes]   - MAX_CHARS * sizeof(unsigned long)
 * [bit-packed payload]     - ceil(total_bits / 8) bytes
 * -----------------------------------------------
 *
 * The frequency table lets us rebuild the Huffman tree exactly on
 * decompression without needing to store the tree structure itself.
 */

#define MAGIC_NUMBER    0xABCD1234UL  /* Identifies our file format   */
#define COMPRESS_EXT    ".huf"         /* Extension for compressed files */

#pragma pack(push, 1)   /* Disable padding for exact binary layout */
typedef struct {
    unsigned long magic;             /* Magic number to verify file type  */
    unsigned long original_size;     /* Original file size in bytes        */
    unsigned long compressed_bits;   /* Total number of bits in payload    */
    unsigned long unique_chars;      /* Number of unique characters        */
    char          original_name[256];/* Original file name (for reference) */
} CompressedHeader;
#pragma pack(pop)

/* Compression statistics returned after a compress/decompress run */
typedef struct {
    unsigned long original_bytes;    /* Bytes in the original file         */
    unsigned long compressed_bytes;  /* Bytes in the compressed payload    */
    unsigned long total_file_bytes;  /* Actual size of the .huf file       */
    double        compression_ratio; /* original / compressed_payload      */
    double        space_saving;      /* (1 - compressed/original) * 100    */
    unsigned long bits_used;         /* Total bits in the encoded stream   */
} CompressionStats;

/* ---- Function prototypes ---- */

/*
 * compress_file
 * Read src_path, Huffman-encode it, write result to dst_path.
 * Populates stats on success.
 * Returns 1 on success, 0 on failure.
 */
int compress_file(const char      *src_path,
                  const char      *dst_path,
                  HuffmanResult   *result,
                  CompressionStats *stats);

/*
 * decompress_file
 * Read a .huf file from src_path, decode it, write plain text to dst_path.
 * Returns 1 on success, 0 on failure.
 */
int decompress_file(const char *src_path,
                    const char *dst_path);

/* Pretty-print compression statistics */
void print_compression_stats(const CompressionStats *stats,
                              const char             *src_path,
                              const char             *dst_path);

#endif /* COMPRESSION_H */