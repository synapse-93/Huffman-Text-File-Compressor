/*
 * huffman.c
 * Implementation of all Huffman coding logic:
 *   - Min-heap (priority queue)
 *   - Tree construction
 *   - Code generation
 *   - Tree / code display
 */

#include "huffman.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* =========================================================================
 *  MIN-HEAP HELPERS
 * ========================================================================= */

/* Swap two HuffmanNode pointers in the heap array */
static void swap_nodes(HuffmanNode **a, HuffmanNode **b)
{
    HuffmanNode *tmp = *a;
    *a = *b;
    *b = tmp;
}

/* Sift a node DOWN the heap to restore the min-heap property */
static void heapify_down(MinHeap *heap, int index)
{
    int smallest = index;
    int left     = 2 * index + 1;
    int right    = 2 * index + 2;

    if (left < heap->size &&
        heap->nodes[left]->frequency < heap->nodes[smallest]->frequency)
    {
        smallest = left;
    }
    if (right < heap->size &&
        heap->nodes[right]->frequency < heap->nodes[smallest]->frequency)
    {
        smallest = right;
    }
    if (smallest != index) {
        swap_nodes(&heap->nodes[smallest], &heap->nodes[index]);
        heapify_down(heap, smallest);
    }
}

/* Sift a node UP the heap to restore the min-heap property */
static void heapify_up(MinHeap *heap, int index)
{
    while (index > 0) {
        int parent = (index - 1) / 2;
        if (heap->nodes[parent]->frequency > heap->nodes[index]->frequency) {
            swap_nodes(&heap->nodes[parent], &heap->nodes[index]);
            index = parent;
        } else {
            break;
        }
    }
}

/* -------------------------------------------------------------------------
 * create_min_heap
 * Allocate and initialise a min-heap with the given capacity.
 * ------------------------------------------------------------------------- */
MinHeap *create_min_heap(int capacity)
{
    MinHeap *heap = (MinHeap *)malloc(sizeof(MinHeap));
    if (!heap) {
        fprintf(stderr, "[ERROR] Failed to allocate MinHeap.\n");
        exit(EXIT_FAILURE);
    }
    heap->nodes    = (HuffmanNode **)malloc(sizeof(HuffmanNode *) * capacity);
    if (!heap->nodes) {
        fprintf(stderr, "[ERROR] Failed to allocate heap nodes array.\n");
        free(heap);
        exit(EXIT_FAILURE);
    }
    heap->size     = 0;
    heap->capacity = capacity;
    return heap;
}

/* -------------------------------------------------------------------------
 * free_min_heap
 * Release the heap structure WITHOUT freeing the stored nodes
 * (the tree owns those after building).
 * ------------------------------------------------------------------------- */
void free_min_heap(MinHeap *heap)
{
    if (!heap) return;
    free(heap->nodes);
    free(heap);
}

/* -------------------------------------------------------------------------
 * insert_heap
 * Add a new node and restore the heap property.
 * ------------------------------------------------------------------------- */
void insert_heap(MinHeap *heap, HuffmanNode *node)
{
    if (heap->size >= heap->capacity) {
        fprintf(stderr, "[ERROR] Heap overflow.\n");
        exit(EXIT_FAILURE);
    }
    heap->nodes[heap->size] = node;
    heapify_up(heap, heap->size);
    heap->size++;
}

/* -------------------------------------------------------------------------
 * extract_min
 * Remove and return the node with the lowest frequency.
 * ------------------------------------------------------------------------- */
HuffmanNode *extract_min(MinHeap *heap)
{
    if (heap->size == 0) return NULL;

    HuffmanNode *min_node = heap->nodes[0];
    heap->size--;
    heap->nodes[0] = heap->nodes[heap->size];
    heapify_down(heap, 0);
    return min_node;
}

/* =========================================================================
 *  NODE CREATION / DESTRUCTION
 * ========================================================================= */

/* -------------------------------------------------------------------------
 * create_node
 * Allocate a single HuffmanNode.
 * ------------------------------------------------------------------------- */
HuffmanNode *create_node(unsigned char ch, unsigned long freq)
{
    HuffmanNode *node = (HuffmanNode *)malloc(sizeof(HuffmanNode));
    if (!node) {
        fprintf(stderr, "[ERROR] Failed to allocate HuffmanNode.\n");
        exit(EXIT_FAILURE);
    }
    node->character = ch;
    node->frequency = freq;
    node->left      = NULL;
    node->right     = NULL;
    return node;
}

/* -------------------------------------------------------------------------
 * free_huffman_tree
 * Recursively free all nodes in the tree.
 * ------------------------------------------------------------------------- */
void free_huffman_tree(HuffmanNode *root)
{
    if (!root) return;
    free_huffman_tree(root->left);
    free_huffman_tree(root->right);
    free(root);
}

/* =========================================================================
 *  CORE HUFFMAN ALGORITHM
 * ========================================================================= */

/* -------------------------------------------------------------------------
 * count_frequencies
 * Walk through the data buffer and tally how often each byte appears.
 * ------------------------------------------------------------------------- */
void count_frequencies(const unsigned char *data,
                        unsigned long        data_len,
                        unsigned long        freq[MAX_CHARS])
{
    unsigned long i;
    memset(freq, 0, sizeof(unsigned long) * MAX_CHARS);
    for (i = 0; i < data_len; i++) {
        freq[(int)data[i]]++;
    }
}

/* -------------------------------------------------------------------------
 * build_huffman_tree
 * Classic Huffman tree construction using a min-heap:
 *   1. Push all characters with non-zero frequency into the heap.
 *   2. Repeatedly extract the two smallest nodes, combine them into a
 *      parent node, and push the parent back.
 *   3. The last remaining node is the tree root.
 * ------------------------------------------------------------------------- */
HuffmanNode *build_huffman_tree(unsigned long freq[MAX_CHARS],
                                 int          *unique_chars)
{
    int      i;
    int      count = 0;
    MinHeap *heap  = create_min_heap(MAX_NODES);

    /* Count unique characters and populate the heap */
    for (i = 0; i < MAX_CHARS; i++) {
        if (freq[i] > 0) {
            HuffmanNode *node = create_node((unsigned char)i, freq[i]);
            insert_heap(heap, node);
            count++;
        }
    }
    *unique_chars = count;

    /* Edge case: only one unique character */
    if (count == 1) {
        HuffmanNode *only   = extract_min(heap);
        HuffmanNode *root   = create_node(0, only->frequency);
        root->left = only;
        free_min_heap(heap);
        return root;
    }

    /* Build the tree */
    while (heap->size > 1) {
        HuffmanNode *left  = extract_min(heap);
        HuffmanNode *right = extract_min(heap);

        /* Internal node: character field unused (set to 0) */
        HuffmanNode *parent = create_node(0, left->frequency + right->frequency);
        parent->left  = left;
        parent->right = right;

        insert_heap(heap, parent);
    }

    HuffmanNode *root = extract_min(heap);
    free_min_heap(heap);
    return root;
}

/* -------------------------------------------------------------------------
 * generate_codes
 * Recursive DFS: when we reach a leaf, record the accumulated code string.
 * ------------------------------------------------------------------------- */
void generate_codes(HuffmanNode  *root,
                    char         *current_code,
                    int           depth,
                    HuffmanCode   codes[MAX_CHARS],
                    int          *code_count)
{
    if (!root) return;

    /* Leaf node */
    if (root->left == NULL && root->right == NULL) {
        current_code[depth] = '\0';
        codes[*code_count].character = root->character;
        strncpy(codes[*code_count].code, current_code, MAX_CODE_LEN - 1);
        codes[*code_count].code[MAX_CODE_LEN - 1] = '\0';
        codes[*code_count].length = depth;
        (*code_count)++;
        return;
    }

    /* Go left -> append '0' */
    if (root->left) {
        current_code[depth] = '0';
        generate_codes(root->left,  current_code, depth + 1,
                        codes, code_count);
    }
    /* Go right -> append '1' */
    if (root->right) {
        current_code[depth] = '1';
        generate_codes(root->right, current_code, depth + 1,
                        codes, code_count);
    }
}

/* -------------------------------------------------------------------------
 * build_huffman_result
 * High-level function: count frequencies, build tree, generate codes.
 * Returns 1 on success, 0 on failure.
 * ------------------------------------------------------------------------- */
int build_huffman_result(const unsigned char *data,
                          unsigned long        data_len,
                          HuffmanResult       *result)
{
    char tmp_code[MAX_CODE_LEN];

    if (!data || data_len == 0 || !result) return 0;

    memset(result, 0, sizeof(HuffmanResult));

    /* Step 1: Frequency analysis */
    count_frequencies(data, data_len, result->freq);

    /* Step 2: Build the tree */
    result->root = build_huffman_tree(result->freq, &result->unique_chars);
    if (!result->root) return 0;

    /* Step 3: Generate codes */
    result->code_count = 0;
    memset(tmp_code, 0, sizeof(tmp_code));
    generate_codes(result->root, tmp_code, 0,
                   result->codes, &result->code_count);

    return 1;
}

/* -------------------------------------------------------------------------
 * free_huffman_result
 * Release all dynamic memory owned by a HuffmanResult.
 * ------------------------------------------------------------------------- */
void free_huffman_result(HuffmanResult *result)
{
    if (!result) return;
    free_huffman_tree(result->root);
    result->root = NULL;
}

/* =========================================================================
 *  DISPLAY FUNCTIONS
 * ========================================================================= */

/* -------------------------------------------------------------------------
 * display_huffman_codes
 * Print the code table in a neat, aligned format.
 * ------------------------------------------------------------------------- */
void display_huffman_codes(const HuffmanResult *result)
{
    int i;

    printf("\n");
    printf("  +-------+----------+--------+----------------------------+\n");
    printf("  | Char  |  ASCII   |  Freq  |  Huffman Code              |\n");
    printf("  +-------+----------+--------+----------------------------+\n");

    for (i = 0; i < result->code_count; i++) {
        unsigned char ch   = result->codes[i].character;
        unsigned long freq = result->freq[(int)ch];

        /* Print printable characters directly; show escape for others */
        if (ch == ' ') {
            printf("  | %-5s | %-8d | %-6lu | %-26s |\n",
                   "SPC", (int)ch, freq, result->codes[i].code);
        } else if (ch == '\n') {
            printf("  | %-5s | %-8d | %-6lu | %-26s |\n",
                   "\\n", (int)ch, freq, result->codes[i].code);
        } else if (ch == '\t') {
            printf("  | %-5s | %-8d | %-6lu | %-26s |\n",
                   "\\t", (int)ch, freq, result->codes[i].code);
        } else if (ch >= 32 && ch < 127) {
            printf("  | '%-3c' | %-8d | %-6lu | %-26s |\n",
                   ch, (int)ch, freq, result->codes[i].code);
        } else {
            printf("  | 0x%-3X | %-8d | %-6lu | %-26s |\n",
                   (int)ch, (int)ch, freq, result->codes[i].code);
        }
    }

    printf("  +-------+----------+--------+----------------------------+\n");
}

/* -------------------------------------------------------------------------
 * display_huffman_tree  (ASCII art, recursive)
 * Prints a sideways tree where the root is on the left and leaves on right.
 *
 * Example output (rotated 90 degrees):
 *
 *         ┌── 'c'(3)
 *     ┌──[5]
 *     │   └── 'b'(2)
 * ──[8]
 *     └── 'a'(3)
 *
 * We use a prefix string to track the indentation level.
 * ------------------------------------------------------------------------- */
void display_huffman_tree(HuffmanNode *root,
                          char        *prefix,
                          int          is_left)
{
    char new_prefix[512];

    if (!root) return;

    /* Print the right subtree first (appears at the top) */
    if (root->right) {
        snprintf(new_prefix, sizeof(new_prefix), "%s%s",
                 prefix,
                 is_left ? "|   " : "    ");
        display_huffman_tree(root->right, new_prefix, 0);
    }

    /* Print current node */
    printf("%s", prefix);
    printf("%s", is_left ? "+-- " : "+-- ");

    if (root->left == NULL && root->right == NULL) {
        /* Leaf: show character */
        unsigned char ch = root->character;
        if (ch == ' ')       printf("'SPC'(%lu)\n", root->frequency);
        else if (ch == '\n') printf("'\\n'(%lu)\n",  root->frequency);
        else if (ch == '\t') printf("'\\t'(%lu)\n",  root->frequency);
        else if (ch >= 32 && ch < 127)
                             printf("'%c'(%lu)\n",    ch, root->frequency);
        else                 printf("0x%X(%lu)\n",   (int)ch, root->frequency);
    } else {
        /* Internal node */
        printf("[%lu]\n", root->frequency);
    }

    /* Print the left subtree (appears at the bottom) */
    if (root->left) {
        snprintf(new_prefix, sizeof(new_prefix), "%s%s",
                 prefix,
                 is_left ? "|   " : "    ");
        display_huffman_tree(root->left, new_prefix, 1);
    }
}

/* -------------------------------------------------------------------------
 * get_code_for_char
 * Linear scan through the code table to find the code for a character.
 * ------------------------------------------------------------------------- */
const char *get_code_for_char(const HuffmanResult *result,
                               unsigned char        ch)
{
    int i;
    for (i = 0; i < result->code_count; i++) {
        if (result->codes[i].character == ch) {
            return result->codes[i].code;
        }
    }
    return NULL;
}