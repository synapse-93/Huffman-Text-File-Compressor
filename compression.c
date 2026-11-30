/*
 * compression.c
 * Implements file compression and decompression using the Huffman codes
 * generated in huffman.c.
 *
 * Binary layout of a .huf file:
 *   [CompressedHeader | frequency_table[256] | bit_packed_data]
 *
 * The bit packing works as follows:
 *   - We maintain an 8-bit buffer (bit_buf) and a counter (bit_count).
 *   - For each character in the input, we write its Huffman code bit by bit.
 *   - When bit_buf is full (8 bits), we flush it to the output file.
 *   - At the end, we flush any remaining bits (padded with zeros).
 *
 * On decompression:
 *   - We read the frequency table, rebuild the tree, then walk the tree
 *     bit by bit through the payload until we have decoded original_size
 *     characters.
 */

#include "compression.h"
#include "huffman.h"
#include "file_handler.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* =========================================================================
 *  INTERNAL BIT-STREAM HELPERS
 * ========================================================================= */

/* -------------------------------------------------------------------------
 * write_bit_string
 * Given a code like "101" and its length, write each bit into the running
 * bit buffer. When the buffer fills to 8 bits, flush one byte to the file.
 * ------------------------------------------------------------------------- */
static void write_bit_string(FILE         *out,
                              const char   *bits,
                              int           len,
                              unsigned char *bit_buf,
                              int           *bit_count,
                              unsigned long *bits_written)
{
    int i;

    for (i = 0; i < len; i++) {
        /* Shift buffer left and insert the new bit */
        *bit_buf = (unsigned char)((*bit_buf << 1) | (bits[i] == '1' ? 1 : 0));
        (*bit_count)++;
        (*bits_written)++;

        if (*bit_count == 8) {
            fwrite(bit_buf, 1, 1, out);
            *bit_buf   = 0;
            *bit_count = 0;
        }
    }
}

/* -------------------------------------------------------------------------
 * flush_bit_buffer
 * After encoding all characters, push any remaining bits (padded with 0s)
 * to the file.
 * ------------------------------------------------------------------------- */
static void flush_bit_buffer(FILE         *out,
                              unsigned char *bit_buf,
                              int           *bit_count)
{
    if (*bit_count > 0) {
        /* Shift remaining bits to the MSB position */
        *bit_buf = (unsigned char)(*bit_buf << (8 - *bit_count));
        fwrite(bit_buf, 1, 1, out);
        *bit_buf   = 0;
        *bit_count = 0;
    }
}

/* =========================================================================
 *  COMPRESS FILE
 * ========================================================================= */

int compress_file(const char       *src_path,
                  const char       *dst_path,
                  HuffmanResult    *result,
                  CompressionStats *stats)
{
    unsigned char *data      = NULL;
    unsigned long  data_len  = 0;
    FILE          *out_file  = NULL;
    CompressedHeader header;
    unsigned long  freq_table[MAX_CHARS];
    unsigned char  bit_buf   = 0;
    int            bit_count = 0;
    unsigned long  bits_written = 0;
    unsigned long  i;
    long           final_size;

    /* --- 1. Load the entire source file into memory --- */
    if (!read_file_into_buffer(src_path, &data, &data_len)) {
        return 0;
    }
    if (data_len == 0) {
        fprintf(stderr, "[ERROR] Source file is empty.\n");
        free(data);
        return 0;
    }

    /* --- 2. Build Huffman tree and codes --- */
    if (!build_huffman_result(data, data_len, result)) {
        fprintf(stderr, "[ERROR] Failed to build Huffman structure.\n");
        free(data);
        return 0;
    }

    /* --- 3. Open destination file --- */
    out_file = fopen(dst_path, "wb");
    if (!out_file) {
        fprintf(stderr, "[ERROR] Cannot open output file: %s\n", dst_path);
        free(data);
        return 0;
    }

    /* --- 4. Copy frequency table (used for decompression) --- */
    memcpy(freq_table, result->freq, sizeof(unsigned long) * MAX_CHARS);

    /* --- 5. Prepare and write the header (placeholder for now) --- */
    memset(&header, 0, sizeof(CompressedHeader));
    header.magic         = MAGIC_NUMBER;
    header.original_size = data_len;
    header.unique_chars  = (unsigned long)result->unique_chars;

    /* Extract just the filename from the path for the header */
    {
        const char *base = strrchr(src_path, '/');
        if (!base) base = strrchr(src_path, '\\');
        if (!base) base = src_path; else base++;
        strncpy(header.original_name, base, 255);
        header.original_name[255] = '\0';
    }

    /* Write header first (we'll update compressed_bits later) */
    fwrite(&header, sizeof(CompressedHeader), 1, out_file);

    /* --- 6. Write the frequency table --- */
    fwrite(freq_table, sizeof(unsigned long), MAX_CHARS, out_file);

    /* --- 7. Build O(1) lookup table and encode bit-packed payload --- */
    {
        const char *code_lut[MAX_CHARS];
        int         len_lut[MAX_CHARS];
        int         c;

        memset((void *)code_lut, 0, sizeof(code_lut));
        memset(len_lut, 0, sizeof(len_lut));
        for (c = 0; c < result->code_count; c++) {
            unsigned char ch = result->codes[c].character;
            code_lut[(int)ch] = result->codes[c].code;
            len_lut[(int)ch]  = result->codes[c].length;
        }

        for (i = 0; i < data_len; i++) {
            unsigned char ch = data[i];
            const char *code = code_lut[(int)ch];
            if (!code) {
                fprintf(stderr, "[ERROR] No code found for character 0x%X\n",
                        (int)ch);
                fclose(out_file);
                free(data);
                return 0;
            }
            write_bit_string(out_file, code, len_lut[(int)ch],
                             &bit_buf, &bit_count, &bits_written);
        }
    }

    /* Flush remaining bits */
    flush_bit_buffer(out_file, &bit_buf, &bit_count);

    /* --- 8. Go back and update header with actual bit count --- */
    header.compressed_bits = bits_written;
    fseek(out_file, 0, SEEK_SET);
    fwrite(&header, sizeof(CompressedHeader), 1, out_file);

    /* Get final file size */
    fseek(out_file, 0, SEEK_END);
    final_size = ftell(out_file);
    fclose(out_file);
    free(data);

    /* --- 9. Populate statistics --- */
    if (stats) {
        stats->original_bytes    = data_len;
        stats->bits_used         = bits_written;
        stats->compressed_bytes  = (bits_written + 7) / 8;
        stats->total_file_bytes  = (unsigned long)final_size;

        if (stats->compressed_bytes > 0) {
            stats->compression_ratio =
                (double)stats->original_bytes / (double)stats->compressed_bytes;
        } else {
            stats->compression_ratio = 0.0;
        }

        if (stats->original_bytes > 0) {
            stats->space_saving =
                (1.0 - (double)stats->compressed_bytes /
                        (double)stats->original_bytes) * 100.0;
        } else {
            stats->space_saving = 0.0;
        }
    }

    return 1;
}

/* =========================================================================
 *  DECOMPRESS FILE
 * ========================================================================= */

int decompress_file(const char *src_path,
                    const char *dst_path)
{
    FILE            *in_file  = NULL;
    FILE            *out_file = NULL;
    CompressedHeader header;
    unsigned long    freq_table[MAX_CHARS];
    HuffmanResult    result;
    HuffmanNode     *current  = NULL;
    unsigned char    byte_buf = 0;
    int              bit_pos  = 0;   /* 0..7, which bit of byte_buf we're on */
    unsigned long    decoded  = 0;
    int              dummy_unique;

    /* --- 1. Open compressed file --- */
    in_file = fopen(src_path, "rb");
    if (!in_file) {
        fprintf(stderr, "[ERROR] Cannot open compressed file: %s\n", src_path);
        return 0;
    }

    /* --- 2. Read and validate header --- */
    if (fread(&header, sizeof(CompressedHeader), 1, in_file) != 1) {
        fprintf(stderr, "[ERROR] Failed to read file header.\n");
        fclose(in_file);
        return 0;
    }
    if (header.magic != MAGIC_NUMBER) {
        fprintf(stderr,
                "[ERROR] Invalid file format. Not a valid .huf file.\n");
        fclose(in_file);
        return 0;
    }

    /* --- 3. Read frequency table --- */
    if (fread(freq_table, sizeof(unsigned long), MAX_CHARS, in_file)
            != MAX_CHARS) {
        fprintf(stderr, "[ERROR] Failed to read frequency table.\n");
        fclose(in_file);
        return 0;
    }

    /* --- 4. Rebuild Huffman tree --- */
    memset(&result, 0, sizeof(HuffmanResult));
    memcpy(result.freq, freq_table, sizeof(unsigned long) * MAX_CHARS);
    result.root = build_huffman_tree(freq_table, &dummy_unique);
    result.unique_chars = dummy_unique;
    if (!result.root) {
        fprintf(stderr, "[ERROR] Failed to rebuild Huffman tree.\n");
        fclose(in_file);
        return 0;
    }

    /* --- 5. Open output file --- */
    out_file = fopen(dst_path, "wb");
    if (!out_file) {
        fprintf(stderr, "[ERROR] Cannot open output file: %s\n", dst_path);
        free_huffman_tree(result.root);
        fclose(in_file);
        return 0;
    }

    /* --- 6. Decode the bit stream --- */
    current = result.root;
    decoded = 0;

    /*
     * Special case: only one unique character.
     * The tree has a root with one left child (a leaf).
     * Every bit in the stream maps to that leaf.
     */
    if (result.root->left && result.root->right == NULL &&
        result.root->left->left == NULL && result.root->left->right == NULL)
    {
        unsigned char ch = result.root->left->character;
        unsigned long k;
        for (k = 0; k < header.original_size; k++) {
            fwrite(&ch, 1, 1, out_file);
        }
        fclose(out_file);
        fclose(in_file);
        free_huffman_tree(result.root);
        return 1;
    }

    /* Bit-by-bit traversal of the Huffman tree */
    while (decoded < header.original_size) {
        /* Read next byte when we've consumed the previous one */
        if (bit_pos == 0) {
            if (fread(&byte_buf, 1, 1, in_file) != 1) {
                /* End of file reached before decoding all characters */
                fprintf(stderr,
                        "[WARNING] Unexpected end of compressed data "
                        "(decoded %lu / %lu chars).\n",
                        decoded, header.original_size);
                break;
            }
        }

        /* Extract the current bit (MSB first) */
        int bit = (byte_buf >> (7 - bit_pos)) & 1;
        bit_pos = (bit_pos + 1) % 8;

        /* Walk the tree */
        if (bit == 0) {
            current = current->left;
        } else {
            current = current->right;
        }

        /* Reached a leaf: emit the character */
        if (current && current->left == NULL && current->right == NULL) {
            fwrite(&current->character, 1, 1, out_file);
            decoded++;
            current = result.root; /* Reset to root for next character */
        }

        /* Safety: if current is NULL something went wrong */
        if (!current) {
            fprintf(stderr, "[ERROR] Tree traversal lost (NULL node).\n");
            break;
        }
    }

    fclose(out_file);
    fclose(in_file);
    free_huffman_tree(result.root);

    if (decoded != header.original_size) {
        fprintf(stderr,
                "[WARNING] Decoded %lu characters, expected %lu.\n",
                decoded, header.original_size);
        return 0;
    }

    return 1;
}

/* =========================================================================
 *  STATISTICS DISPLAY
 * ========================================================================= */

void print_compression_stats(const CompressionStats *stats,
                              const char             *src_path,
                              const char             *dst_path)
{
    if (!stats) return;

    printf("\n");
    printf("  +=======================================================+\n");
    printf("  |           COMPRESSION STATISTICS REPORT               |\n");
    printf("  +=======================================================+\n");
    printf("  |  Source File    : %-35s|\n", src_path);
    printf("  |  Output File    : %-35s|\n", dst_path);
    printf("  +-------------------------------------------------------+\n");
    printf("  |  Original Size  : %-8lu bytes                      |\n",
           stats->original_bytes);
    printf("  |  Payload Bits   : %-10lu bits                    |\n",
           stats->bits_used);
    printf("  |  Payload Bytes  : %-8lu bytes                      |\n",
           stats->compressed_bytes);
    printf("  |  Total .huf Size: %-8lu bytes (incl. header+tree)  |\n",
           stats->total_file_bytes);
    printf("  +-------------------------------------------------------+\n");
    printf("  |  Compression Ratio  : %-6.2f : 1                    |\n",
           stats->compression_ratio);
    printf("  |  Space Saving       : %-6.2f %%                      |\n",
           stats->space_saving);
    printf("  +=======================================================+\n");

    if (stats->space_saving > 0) {
        printf("\n  [OK] Compression successful. Saved %.2f%% of original size.\n",
               stats->space_saving);
    } else {
        printf("\n  [NOTE] Compressed payload is larger than original.\n");
        printf("         This is normal for very small or random files.\n");
        printf("         The header/tree overhead dominates for tiny inputs.\n");
    }
}