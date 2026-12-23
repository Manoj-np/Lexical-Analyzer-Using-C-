#include <stdio.h>
#include <stdlib.h>
#include "lexer.h"

int main(int argc, char *argv[])
{
    /* 1. Check command-line argument and ".c" extension. */
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <file.c>\n", argc > 0 ? argv[0] : "./lexer");
        return 1;
    }
    if (!is_valid_c_file(argv[1])) {
        fprintf(stderr, "ERROR: Please provide a valid .c file\n");
        return 1;
    }
    printf("Filename validation successful: %s\n", argv[1]);

    /* 2. Read the entire source file into dynamic memory. */
    size_t size = 0;
    char *code = read_file(argv[1], &size);
    if (!code) {
        return 1;
    }
    printf("\n------- FILE CONTENTS (%lu bytes) -------\n\n%s\n",
           (unsigned long)size, code);

    /* 3. Clean comments and extra spaces in place using pointers. */
    int errors = remove_comments(code);
    remove_extra_spaces(code);

    /* 4. Scan tokens and build the symbol table. */
    TokenList tokens = { NULL, 0, 0 };
    SymbolTable symbols = { NULL, 0, 0 };

    errors += tokenize(code, &tokens);
    if (!build_symbol_table(&symbols, &tokens)) {
        errors++;
    }

    /* 5. Print results. */
    print_tokens(&tokens);
    print_summary(&tokens, errors);
    print_symbol_table(&symbols);

    /* 6. Free all dynamically allocated memory. */
    free_symbol_table(&symbols);
    free_tokens(&tokens);
    free(code);

    return errors > 0 ? 1 : 0;
}
