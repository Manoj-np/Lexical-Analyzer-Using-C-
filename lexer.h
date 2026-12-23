#ifndef LEXER_H
#define LEXER_H

#include <stddef.h>

typedef enum {
    TOKEN_KEYWORD,
    TOKEN_IDENTIFIER,
    TOKEN_INTEGER_CONSTANT,
    TOKEN_FLOATING_CONSTANT,
    TOKEN_STRING_LITERAL,
    TOKEN_CHAR_LITERAL,
    TOKEN_OPERATOR,
    TOKEN_SPECIAL_SYMBOL,
    TOKEN_PREPROCESSOR,
    TOKEN_INVALID_CONSTANT,
    TOKEN_INVALID_STRING,
    TOKEN_INVALID_CHAR,
    TOKEN_UNKNOWN,
    TOKEN_TYPE_COUNT
} TokenType;

typedef struct {
    TokenType type;
    char *lexeme;
    int line;
} Token;

typedef struct {
    Token *items;
    size_t count;
    size_t capacity;
} TokenList;

typedef struct {
    char *name;
    const char *kind;
    int first_line;
    size_t count;
} SymbolEntry;

typedef struct {
    SymbolEntry *entries;
    size_t count;
    size_t capacity;
} SymbolTable;

/* File validation and loading (uses file handling + dynamic memory allocation). */
int validate_filename(const char *filename);
char *read_source_file(const char *filename, size_t *out_size);

/* Source preprocessing (in-place using pointers). */
int remove_comments(char *data);
void remove_extra_spaces(char *data);

/* Token utilities and dynamic token list management. */
int is_keyword(const char *str);
const char *token_type_name(TokenType type);
void token_list_init(TokenList *list);
int token_list_push(TokenList *list, TokenType type, const char *start, size_t len, int line);
void token_list_free(TokenList *list);

/* Lexical analysis and reporting. */
int tokenize(const char *data, TokenList *tokens);
void print_tokens(const TokenList *tokens);
void print_summary(const TokenList *tokens, int error_count);
int check_missing_semicolon(const char *data, size_t pos, int line_count);

/* Dynamic symbol table for unique identifiers. */
void symbol_table_init(SymbolTable *table);
int symbol_table_build(SymbolTable *table, const TokenList *tokens);
void symbol_table_print(const SymbolTable *table);
void symbol_table_free(SymbolTable *table);

#endif
