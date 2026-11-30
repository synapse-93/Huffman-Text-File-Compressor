/*
 * huffman.h
 * Header file for Huffman coding operations.
 * Defines all data structures and function prototypes.
 */

#ifndef HUFFMAN_H
#define HUFFMAN_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Maximum number of unique ASCII characters we support */
#define MAX_CHARS       256

/* Maximum length a single Huffman code can reach (depth of tree) */
#define MAX_CODE_LEN    256

/* Maximum nodes in the heap (2 * MAX_CHARS - 1 for a full binary tree) */
#define MAX_NODES       512

/* -----------------------------------------------------------------------
 * HuffmanNode
 * Each node in the Huffman tree stores:
 *   - character  : the ASCII character (meaningful only in leaf nodes)
 *   - frequency  : how often this character (or combined group) appears
 *   - left/right : child pointers
 * --------------------------------------------------------------------- */
typedef struct HuffmanNode {
    unsigned char       character;
    unsigned long       frequency;
    struct HuffmanNode *left;
    struct HuffmanNode *right;
} HuffmanNode;

/* -----------------------------------------------------------------------
 * MinHeap
 * A simple array-based min-heap (priority queue) used to build the tree.
 * --------------------------------------------------------------------- */
typedef struct {
    HuffmanNode **nodes;   /* Array of pointers to HuffmanNodes */
    int           size;    /* Current number of elements          */
    int           capacity;/* Maximum capacity                    */
} MinHeap;

/* -----------------------------------------------------------------------
 * HuffmanCode
 * Stores the binary code string generated for a single character.
 * --------------------------------------------------------------------- */
typedef struct {
    unsigned char character;
    char          code[MAX_CODE_LEN]; /* e.g. "101" stored as a string */
    int           length;             /* number of bits in the code    */
} HuffmanCode;

/* -----------------------------------------------------------------------
 * HuffmanResult
 * Aggregates the full result of a Huffman encoding session.
 * --------------------------------------------------------------------- */
typedef struct {
    HuffmanNode *root;                  /* Root of the Huffman tree        */
    HuffmanCode  codes[MAX_CHARS];      /* Code table, indexed by character */
    int          code_count;            /* How many unique codes exist      */
    unsigned long freq[MAX_CHARS];      /* Raw frequency array              */
    int           unique_chars;         /* Number of unique characters      */
} HuffmanResult;

/* ---- Function prototypes ---- */

/* Create a fresh heap capable of holding 'capacity' nodes */
MinHeap    *create_min_heap(int capacity);

/* Free a heap (does NOT free the nodes inside) */
void        free_min_heap(MinHeap *heap);

/* Insert a node into the heap */
void        insert_heap(MinHeap *heap, HuffmanNode *node);

/* Remove and return the minimum-frequency node */
HuffmanNode *extract_min(MinHeap *heap);

/* Create a new HuffmanNode */
HuffmanNode *create_node(unsigned char ch, unsigned long freq);

/* Free the entire Huffman tree recursively */
void         free_huffman_tree(HuffmanNode *root);

/* Count character frequencies from a buffer */
void         count_frequencies(const unsigned char *data,
                                unsigned long         data_len,
                                unsigned long         freq[MAX_CHARS]);

/* Build the Huffman tree and return its root */
HuffmanNode *build_huffman_tree(unsigned long freq[MAX_CHARS],
                                int          *unique_chars);

/* Generate Huffman codes from the tree; stores them in result */
void         generate_codes(HuffmanNode  *root,
                             char         *current_code,
                             int           depth,
                             HuffmanCode   codes[MAX_CHARS],
                             int          *code_count);

/* High-level: build tree + generate codes, populate HuffmanResult */
int          build_huffman_result(const unsigned char *data,
                                  unsigned long        data_len,
                                  HuffmanResult       *result);

/* Free everything inside a HuffmanResult */
void         free_huffman_result(HuffmanResult *result);

/* Display all Huffman codes in a formatted table */
void         display_huffman_codes(const HuffmanResult *result);

/* Print an ASCII representation of the Huffman tree */
void         display_huffman_tree(HuffmanNode *root,
                                  char        *prefix,
                                  int          is_left);

/* Look up the code for a given character; returns NULL if not found */
const char  *get_code_for_char(const HuffmanResult *result,
                                unsigned char        ch);

#endif /* HUFFMAN_H */