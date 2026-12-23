/*
 * PROJECT NAME : LEXICAL ANALYZER
 *
 * Reads a C source file, removes single-line and multi-line comments,
 * normalizes extra whitespace, scans and classifies C tokens with line
 * numbers, and reports basic lexical and delimiter/semicolon errors.
 */

#include <stdio.h>
#include <stdlib.h>
#include "lexer.h"

int main(int argc, char *argv[])
{
    if (argc < 2) {
        fprintf(stderr, "ERROR: Invalid arguments\n");
        fprintf(stderr, "Usage: %s <input_filename.c>\n", argc > 0 ? argv[0] : "./lexer");
        return 1;
    }

    if (!validate_filename(argv[1])) {
        fprintf(stderr, "ERROR: Please provide a valid .c source file\n");
        return 1;
    }

    printf("Filename validation successful: %s\n", argv[1]);

    size_t file_size = 0;
    char *source = read_source_file(argv[1], &file_size);
    if (source == NULL) {
        return 1;
    }

    printf("\n------- FILE CONTENTS (%lu bytes) -------\n\n", (unsigned long)file_size);
    printf("%s\n", source);

    int comment_errors = remove_comments(source);
    remove_extra_spaces(source);

    TokenList tokens;
    token_list_init(&tokens);

    int lex_errors = tokenize(source, &tokens);
    int total_errors = comment_errors + lex_errors;

    SymbolTable symbols;
    symbol_table_init(&symbols);
    if (!symbol_table_build(&symbols, &tokens)) {
        total_errors++;
    }

    print_tokens(&tokens);
    print_summary(&tokens, total_errors);
    symbol_table_print(&symbols);

    symbol_table_free(&symbols);
    token_list_free(&tokens);
    free(source);

    return total_errors > 0 ? 1 : 0;
}
