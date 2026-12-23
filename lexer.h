#ifndef LEXER_H
#define LEXER_H

#include <stddef.h>

/* All token categories produced by the lexer. */
typedef enum {
    TOK_KEYWORD,
    TOK_IDENTIFIER,
    TOK_INT,
    TOK_FLOAT,
    TOK_STRING,
    TOK_CHAR,
    TOK_OPERATOR,
    TOK_SYMBOL,
    TOK_PREPROCESSOR,
    TOK_INVALID_NUM,
    TOK_INVALID_STR,
    TOK_INVALID_CHAR,
    TOK_UNKNOWN,
    TOK_COUNT
} TokenType;

/* One token: type + copied text + source line number. */
typedef struct {
    TokenType type;
    char *lexeme;
    int line;
} Token;

/* Growable array of tokens (uses malloc/realloc). */
typedef struct {
    Token *items;
    size_t count;
    size_t capacity;
} TokenList;

/* One unique identifier entry in the symbol table. */
typedef struct {
    char *name;
    const char *kind;   /* "function" or "identifier" */
    int first_line;
    size_t count;
} Symbol;

/* Growable symbol table (uses malloc/realloc). */
typedef struct {
    Symbol *items;
    size_t count;
    size_t capacity;
} SymbolTable;

/* Main pipeline functions (implemented in lexer.c). */
int is_valid_c_file(const char *filename);
char *read_file(const char *filename, size_t *out_size);
int remove_comments(char *src);
void remove_extra_spaces(char *src);
int tokenize(const char *code, TokenList *tokens);
int build_symbol_table(SymbolTable *table, const TokenList *tokens);

/* Printing and cleanup helpers. */
void print_tokens(const TokenList *tokens);
void print_summary(const TokenList *tokens, int errors);
void print_symbol_table(const SymbolTable *table);
void free_tokens(TokenList *tokens);
void free_symbol_table(SymbolTable *table);

#endif
