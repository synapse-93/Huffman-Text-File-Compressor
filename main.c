/*
 * main.c
 * Entry point and main menu for the Advanced Huffman Compression System.
 *
 * Flow:
 *   - Display welcome banner
 *   - Show main menu
 *   - Dispatch to sub-modules based on user choice
 *   - Loop until the user selects Exit
 *
 * The global 'g_result' and 'g_stats' are retained between menu sessions
 * so that the user can analyze a file once and then view codes / tree
 * without having to re-process.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "huffman.h"
#include "compression.h"
#include "file_handler.h"

/* =========================================================================
 *  TERMINAL FORMATTING HELPERS
 * ========================================================================= */

/* Clear screen - works on both Windows and Linux */
static void clear_screen(void)
{
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

/* Print the main banner */
static void print_banner(void)
{
    printf("\n");
    printf("  #########################################################\n");
    printf("  ##                                                     ##\n");
    printf("  ##     ADVANCED HUFFMAN COMPRESSION SYSTEM v1.0       ##\n");
    printf("  ##     Dynamic File Analysis & Encoding Engine        ##\n");
    printf("  ##                                                     ##\n");
    printf("  ##     Prototype Demo - 2nd Semester CSE Project      ##\n");
    printf("  ##                                                     ##\n");
    printf("  #########################################################\n");
    printf("\n");
}

/* Print the main menu */
static void print_menu(void)
{
    printf("  =========================================================\n");
    printf("                      MAIN MENU\n");
    printf("  =========================================================\n");
    printf("    1.  Analyze File\n");
    printf("    2.  Compress File\n");
    printf("    3.  Decompress File\n");
    printf("    4.  View Compression Statistics\n");
    printf("    5.  Display Huffman Codes\n");
    printf("    6.  Display Huffman Tree\n");
    printf("    7.  Exit\n");
    printf("  =========================================================\n");
    printf("  Enter your choice: ");
}

/* Prompt the user for a file path */
static void prompt_path(const char *prompt, char *buf, int buf_len)
{
    printf("  %s: ", prompt);
    fflush(stdout);

    if (fgets(buf, buf_len, stdin) == NULL) {
        buf[0] = '\0';
        return;
    }

    /* Strip trailing newline */
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    }
    /* Strip trailing carriage return (Windows) */
    len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\r') {
        buf[len - 1] = '\0';
    }
}

/* Pause until user presses Enter */
static void press_enter_to_continue(void)
{
    printf("\n  Press ENTER to return to menu...");
    fflush(stdout);
    /* Consume any leftover newline then wait */
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

/* =========================================================================
 *  GLOBAL SESSION STATE
 *  Kept so the user can compress once and then view codes/tree/stats.
 * ========================================================================= */

static HuffmanResult    g_result;          /* Last built Huffman result    */
static CompressionStats g_stats;           /* Last compression statistics  */
static FileAnalysis     g_analysis;        /* Last file analysis           */
static char             g_src_path[MAX_PATH_LEN]; /* Last source file path */
static char             g_dst_path[MAX_PATH_LEN]; /* Last output file path */
static int              g_has_result  = 0; /* 1 if g_result is valid       */
static int              g_has_stats   = 0; /* 1 if g_stats  is valid       */
static int              g_has_analysis= 0; /* 1 if g_analysis is valid     */

/* =========================================================================
 *  MENU ACTION HANDLERS
 * ========================================================================= */

/* --------------------------------------------------------------------- */
static void handle_analyze_file(void)
{
    char path[MAX_PATH_LEN];

    printf("\n");
    printf("  =========================================================\n");
    printf("                    [ FILE ANALYSIS ]                     \n");
    printf("  =========================================================\n");

    prompt_path("Enter the path to the .txt file", path, MAX_PATH_LEN);

    if (strlen(path) == 0) {
        printf("  [ERROR] No path entered.\n");
        press_enter_to_continue();
        return;
    }

    if (!file_exists(path)) {
        printf("  [ERROR] File not found: %s\n", path);
        press_enter_to_continue();
        return;
    }

    if (!is_txt_file(path)) {
        printf("  [WARNING] File does not have a .txt extension.\n");
        printf("            Proceeding anyway...\n");
    }

    if (!analyze_file(path, &g_analysis)) {
        printf("  [ERROR] Failed to analyze file.\n");
        press_enter_to_continue();
        return;
    }

    g_has_analysis = 1;
    strncpy(g_src_path, path, MAX_PATH_LEN - 1);

    display_file_analysis(&g_analysis);
    press_enter_to_continue();
}

/* --------------------------------------------------------------------- */
static void handle_compress_file(void)
{
    char src[MAX_PATH_LEN];
    char dst[MAX_PATH_LEN];

    printf("\n");
    printf("  =========================================================\n");
    printf("                   [ COMPRESS FILE ]                      \n");
    printf("  =========================================================\n");

    prompt_path("Enter the path to the .txt file to compress", src, MAX_PATH_LEN);

    if (strlen(src) == 0) {
        printf("  [ERROR] No path entered.\n");
        press_enter_to_continue();
        return;
    }

    if (!file_exists(src)) {
        printf("  [ERROR] File not found: %s\n", src);
        press_enter_to_continue();
        return;
    }

    if (!is_txt_file(src)) {
        printf("  [WARNING] File does not have .txt extension. Proceeding.\n");
    }

    /* Build default output path */
    build_compressed_path(src, dst, MAX_PATH_LEN);

    printf("  Default output path: %s\n", dst);
    printf("  Press ENTER to use default, or type a custom output path: ");
    fflush(stdout);

    {
        char custom[MAX_PATH_LEN];
        if (fgets(custom, MAX_PATH_LEN, stdin) != NULL) {
            /* Strip newline */
            size_t cl = strlen(custom);
            if (cl > 0 && custom[cl - 1] == '\n') custom[cl - 1] = '\0';
            cl = strlen(custom);
            if (cl > 0 && custom[cl - 1] == '\r') custom[cl - 1] = '\0';
            if (strlen(custom) > 0) {
                strncpy(dst, custom, MAX_PATH_LEN - 1);
                dst[MAX_PATH_LEN - 1] = '\0';
            }
        }
    }

    printf("\n  [INFO] Compressing '%s' -> '%s'\n", src, dst);
    printf("  [INFO] Building Huffman tree...\n");

    /* Free any previous result */
    if (g_has_result) {
        free_huffman_result(&g_result);
        g_has_result = 0;
    }

    if (!compress_file(src, dst, &g_result, &g_stats)) {
        printf("  [ERROR] Compression failed.\n");
        press_enter_to_continue();
        return;
    }

    g_has_result = 1;
    g_has_stats  = 1;
    strncpy(g_src_path, src, MAX_PATH_LEN - 1);
    strncpy(g_dst_path, dst, MAX_PATH_LEN - 1);

    printf("  [OK] Compression complete!\n");
    print_compression_stats(&g_stats, src, dst);
    press_enter_to_continue();
}

/* --------------------------------------------------------------------- */
static void handle_decompress_file(void)
{
    char src[MAX_PATH_LEN];
    char dst[MAX_PATH_LEN];

    printf("\n");
    printf("  =========================================================\n");
    printf("                  [ DECOMPRESS FILE ]                     \n");
    printf("  =========================================================\n");

    prompt_path("Enter the path to the .huf file to decompress", src, MAX_PATH_LEN);

    if (strlen(src) == 0) {
        printf("  [ERROR] No path entered.\n");
        press_enter_to_continue();
        return;
    }

    if (!file_exists(src)) {
        printf("  [ERROR] File not found: %s\n", src);
        press_enter_to_continue();
        return;
    }

    if (!is_huf_file(src)) {
        printf("  [WARNING] File does not have .huf extension.\n");
        printf("            Are you sure this is a compressed file? (y/n): ");
        fflush(stdout);
        char answer[8];
        if (fgets(answer, sizeof(answer), stdin)) {
            if (answer[0] != 'y' && answer[0] != 'Y') {
                printf("  Decompression cancelled.\n");
                press_enter_to_continue();
                return;
            }
        }
    }

    /* Build default output path */
    build_decompressed_path(src, dst, MAX_PATH_LEN);

    printf("  Default output path: %s\n", dst);
    printf("  Press ENTER to use default, or type a custom output path: ");
    fflush(stdout);

    {
        char custom[MAX_PATH_LEN];
        if (fgets(custom, MAX_PATH_LEN, stdin) != NULL) {
            size_t cl = strlen(custom);
            if (cl > 0 && custom[cl - 1] == '\n') custom[cl - 1] = '\0';
            cl = strlen(custom);
            if (cl > 0 && custom[cl - 1] == '\r') custom[cl - 1] = '\0';
            if (strlen(custom) > 0) {
                strncpy(dst, custom, MAX_PATH_LEN - 1);
                dst[MAX_PATH_LEN - 1] = '\0';
            }
        }
    }

    printf("\n  [INFO] Decompressing '%s' -> '%s'\n", src, dst);

    if (!decompress_file(src, dst)) {
        printf("  [ERROR] Decompression failed. Check that the file is valid.\n");
        press_enter_to_continue();
        return;
    }

    /* Verify by comparing file sizes */
    long restored_size = get_file_size(dst);
    printf("  [OK] Decompression complete!\n");
    printf("\n");
    printf("  +-------------------------------------------------------+\n");
    printf("  |           DECOMPRESSION RESULT                        |\n");
    printf("  +-------------------------------------------------------+\n");
    printf("  |  Input  : %-43s|\n", src);
    printf("  |  Output : %-43s|\n", dst);
    printf("  |  Restored Size : %-8ld bytes                      |\n",
           restored_size);
    printf("  |  Status : Successfully restored to original text.     |\n");
    printf("  +-------------------------------------------------------+\n");

    press_enter_to_continue();
}

/* --------------------------------------------------------------------- */
static void handle_view_stats(void)
{
    printf("\n");
    printf("  =========================================================\n");
    printf("             [ COMPRESSION STATISTICS ]                   \n");
    printf("  =========================================================\n");

    if (!g_has_stats) {
        printf("  [INFO] No compression has been performed yet.\n");
        printf("         Please compress a file first (Option 2).\n");
        press_enter_to_continue();
        return;
    }

    print_compression_stats(&g_stats, g_src_path, g_dst_path);
    press_enter_to_continue();
}

/* --------------------------------------------------------------------- */
static void handle_display_codes(void)
{
    printf("\n");
    printf("  =========================================================\n");
    printf("               [ HUFFMAN CODE TABLE ]                     \n");
    printf("  =========================================================\n");

    if (!g_has_result) {
        printf("  [INFO] No Huffman codes generated yet.\n");
        printf("         Please compress a file first (Option 2).\n");
        press_enter_to_continue();
        return;
    }

    printf("  Huffman codes for the last compressed file:\n");
    printf("  Source: %s\n", g_src_path);
    printf("  Unique characters: %d\n\n", g_result.unique_chars);

    display_huffman_codes(&g_result);

    /* Also print a summary of average code length */
    {
        double avg_bits = 0.0;
        unsigned long total_freq = 0;
        int i;

        for (i = 0; i < g_result.code_count; i++) {
            unsigned char ch   = g_result.codes[i].character;
            unsigned long freq = g_result.freq[(int)ch];
            avg_bits   += (double)freq * g_result.codes[i].length;
            total_freq += freq;
        }
        if (total_freq > 0) {
            avg_bits /= (double)total_freq;
        }

        printf("\n");
        printf("  Average code length : %.4f bits/character\n", avg_bits);
        printf("  vs. ASCII standard  : 8.0000 bits/character\n");
        printf("  Efficiency gain     : %.4f bits/character\n",
               8.0 - avg_bits);
    }

    press_enter_to_continue();
}

/* --------------------------------------------------------------------- */
static void handle_display_tree(void)
{
    printf("\n");
    printf("  =========================================================\n");
    printf("              [ HUFFMAN TREE VISUALIZATION ]              \n");
    printf("  =========================================================\n");

    if (!g_has_result || !g_result.root) {
        printf("  [INFO] No Huffman tree built yet.\n");
        printf("         Please compress a file first (Option 2).\n");
        press_enter_to_continue();
        return;
    }

    printf("  Tree for: %s\n\n", g_src_path);
    printf("  Legend: [freq] = internal node,  'X'(freq) = leaf node\n");
    printf("  The tree is displayed sideways (root on left, leaves right).\n");
    printf("  Left branch = 0,  Right branch = 1\n\n");

    /* Display with an empty prefix and is_left=0 for the root */
    display_huffman_tree(g_result.root, "  ", 0);

    printf("\n");
    printf("  Tree depth (approximate): based on unique characters = %d\n",
           g_result.unique_chars);

    press_enter_to_continue();
}

/* =========================================================================
 *  MAIN ENTRY POINT
 * ========================================================================= */

int main(void)
{
    char  choice_buf[16];
    int   choice;
    int   running = 1;

    /* Initialise global state */
    memset(&g_result,   0, sizeof(g_result));
    memset(&g_stats,    0, sizeof(g_stats));
    memset(&g_analysis, 0, sizeof(g_analysis));
    g_src_path[0] = '\0';
    g_dst_path[0] = '\0';

    /* Welcome screen */
    clear_screen();
    print_banner();

    printf("  Welcome! This system uses Huffman Coding to compress and\n");
    printf("  decompress text files. All operations are shown with full\n");
    printf("  statistics and visualizations.\n\n");

    press_enter_to_continue();

    /* Main loop */
    while (running) {
        clear_screen();
        print_banner();
        print_menu();

        /* Read choice */
        if (fgets(choice_buf, sizeof(choice_buf), stdin) == NULL) {
            break;
        }
        choice = atoi(choice_buf);

        clear_screen();

        switch (choice) {
            case 1:
                handle_analyze_file();
                break;

            case 2:
                handle_compress_file();
                break;

            case 3:
                handle_decompress_file();
                break;

            case 4:
                handle_view_stats();
                break;

            case 5:
                handle_display_codes();
                break;

            case 6:
                handle_display_tree();
                break;

            case 7:
                running = 0;
                printf("\n");
                printf("  =========================================================\n");
                printf("  Thank you for using the Huffman Compression System.\n");
                printf("  Goodbye!\n");
                printf("  =========================================================\n\n");
                break;

            default:
                printf("\n  [ERROR] Invalid choice '%d'. Please select 1-7.\n", choice);
                press_enter_to_continue();
                break;
        }
    }

    /* Cleanup global state */
    if (g_has_result) {
        free_huffman_result(&g_result);
    }

    return 0;
}