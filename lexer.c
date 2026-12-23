#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lexer.h"

/* Standard C89/C99/C11 keywords. */
static const char *const KEYWORDS[] = {
    "auto", "break", "case", "char", "const", "continue", "default", "do",
    "double", "else", "enum", "extern", "float", "for", "goto", "if",
    "inline", "int", "long", "register", "restrict", "return", "short", "signed",
    "sizeof", "static", "struct", "switch", "typedef", "union", "unsigned", "void",
    "volatile", "while",
    "_Alignas", "_Alignof", "_Atomic", "_Bool", "_Complex", "_Generic",
    "_Imaginary", "_Noreturn", "_Static_assert", "_Thread_local"
};

static const size_t KEYWORD_COUNT = sizeof(KEYWORDS) / sizeof(KEYWORDS[0]);

/* Multi-character operators ordered longest-match first. */
static const char *const MULTI_OPERATORS[] = {
    "<<=", ">>=",
    "++", "--", "+=", "-=", "*=", "/=", "%=",
    "==", "!=", ">=", "<=", "&&", "||",
    "<<", ">>", "&=", "|=", "^=", "->"
};

static const size_t MULTI_OPERATOR_COUNT = sizeof(MULTI_OPERATORS) / sizeof(MULTI_OPERATORS[0]);

static const char SINGLE_OPERATORS[] = {
    '+', '-', '*', '/', '%', '=', '>', '<',
    '&', '|', '^', '~', '!', '?', ':', '.'
};

static const size_t SINGLE_OPERATOR_COUNT = sizeof(SINGLE_OPERATORS) / sizeof(SINGLE_OPERATORS[0]);

static const char SPECIAL_SYMBOLS[] = {
    '(', ')', '{', '}', '[', ']', ';', ','
};

static const size_t SPECIAL_SYMBOL_COUNT = sizeof(SPECIAL_SYMBOLS) / sizeof(SPECIAL_SYMBOLS[0]);

typedef struct {
    char *ch;
    int *line;
    size_t top;
    size_t capacity;
} DelimStack;

static int delim_stack_push(DelimStack *stack, char ch, int line)
{
    if (stack->top == stack->capacity) {
        size_t new_cap = stack->capacity == 0 ? 16 : stack->capacity * 2;
        char *new_ch = realloc(stack->ch, new_cap * sizeof(*new_ch));
        if (new_ch == NULL) {
            return 0;
        }
        stack->ch = new_ch;

        int *new_line = realloc(stack->line, new_cap * sizeof(*new_line));
        if (new_line == NULL) {
            return 0;
        }
        stack->line = new_line;
        stack->capacity = new_cap;
    }

    stack->ch[stack->top] = ch;
    stack->line[stack->top] = line;
    stack->top++;
    return 1;
}

static void delim_stack_free(DelimStack *stack)
{
    free(stack->ch);
    free(stack->line);
    stack->ch = NULL;
    stack->line = NULL;
    stack->top = 0;
    stack->capacity = 0;
}

static int is_single_operator(char ch)
{
    for (size_t i = 0; i < SINGLE_OPERATOR_COUNT; i++) {
        if (ch == SINGLE_OPERATORS[i]) {
            return 1;
        }
    }
    return 0;
}

static int is_special_symbol(char ch)
{
    for (size_t i = 0; i < SPECIAL_SYMBOL_COUNT; i++) {
        if (ch == SPECIAL_SYMBOLS[i]) {
            return 1;
        }
    }
    return 0;
}

static int is_ident_start(unsigned char ch)
{
    return isalpha(ch) || ch == '_';
}

static int is_ident_char(unsigned char ch)
{
    return isalnum(ch) || ch == '_';
}

static int matches_keyword_word(const char *s, const char *kw)
{
    size_t len = strlen(kw);
    if (strncmp(s, kw, len) != 0) {
        return 0;
    }
    return !is_ident_char((unsigned char)s[len]);
}

static char *copy_lexeme(const char *start, size_t len)
{
    char *copy = malloc(len + 1);
    if (copy == NULL) {
        return NULL;
    }
    if (len > 0) {
        memcpy(copy, start, len);
    }
    copy[len] = '\0';
    return copy;
}

int is_keyword(const char *str)
{
    if (str == NULL) {
        return 0;
    }
    for (size_t i = 0; i < KEYWORD_COUNT; i++) {
        if (strcmp(str, KEYWORDS[i]) == 0) {
            return 1;
        }
    }
    return 0;
}

const char *token_type_name(TokenType type)
{
    switch (type) {
        case TOKEN_KEYWORD:           return "KEYWORD";
        case TOKEN_IDENTIFIER:        return "IDENTIFIER";
        case TOKEN_INTEGER_CONSTANT:  return "INTEGER CONSTANT";
        case TOKEN_FLOATING_CONSTANT: return "FLOATING CONSTANT";
        case TOKEN_STRING_LITERAL:    return "STRING LITERAL";
        case TOKEN_CHAR_LITERAL:      return "CHARACTER LITERAL";
        case TOKEN_OPERATOR:          return "OPERATOR";
        case TOKEN_SPECIAL_SYMBOL:    return "SPECIAL SYMBOL";
        case TOKEN_PREPROCESSOR:      return "PREPROCESSOR DIRECTIVE";
        case TOKEN_INVALID_CONSTANT:  return "INVALID CONSTANT";
        case TOKEN_INVALID_STRING:    return "INVALID STRING LITERAL";
        case TOKEN_INVALID_CHAR:      return "INVALID CHAR LITERAL";
        case TOKEN_UNKNOWN:           return "UNKNOWN TOKEN";
        default:                      return "UNKNOWN TOKEN";
    }
}

void token_list_init(TokenList *list)
{
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

int token_list_push(TokenList *list, TokenType type, const char *start, size_t len, int line)
{
    if (list->count == list->capacity) {
        size_t new_cap = list->capacity == 0 ? 64 : list->capacity * 2;
        Token *new_items = realloc(list->items, new_cap * sizeof(*new_items));
        if (new_items == NULL) {
            fprintf(stderr, "ERROR: Out of memory while storing tokens\n");
            return 0;
        }
        list->items = new_items;
        list->capacity = new_cap;
    }

    char *lexeme = copy_lexeme(start, len);
    if (lexeme == NULL) {
        fprintf(stderr, "ERROR: Out of memory while copying token lexeme\n");
        return 0;
    }

    list->items[list->count].type = type;
    list->items[list->count].lexeme = lexeme;
    list->items[list->count].line = line;
    list->count++;
    return 1;
}

void token_list_free(TokenList *list)
{
    for (size_t i = 0; i < list->count; i++) {
        free(list->items[i].lexeme);
    }
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

int validate_filename(const char *filename)
{
    if (filename == NULL || filename[0] == '\0') {
        return 0;
    }

    const char *base = filename;
    const char *slash = strrchr(filename, '/');
    const char *bslash = strrchr(filename, '\\');
    if (slash != NULL && slash >= base) {
        base = slash + 1;
    }
    if (bslash != NULL && bslash >= base) {
        base = bslash + 1;
    }

    const char *extension = strrchr(base, '.');
    if (extension == NULL || extension == base) {
        return 0;
    }

    return strcmp(extension, ".c") == 0;
}

char *read_source_file(const char *filename, size_t *out_size)
{
    FILE *fp = fopen(filename, "rb");
    if (fp == NULL) {
        fprintf(stderr, "ERROR: Unable to open file '%s'\n", filename);
        return NULL;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fprintf(stderr, "ERROR: Unable to seek file '%s'\n", filename);
        fclose(fp);
        return NULL;
    }

    long size = ftell(fp);
    if (size < 0) {
        fprintf(stderr, "ERROR: Unable to determine size of file '%s'\n", filename);
        fclose(fp);
        return NULL;
    }

    rewind(fp);

    char *buffer = malloc((size_t)size + 1);
    if (buffer == NULL) {
        fprintf(stderr, "ERROR: Memory allocation failed\n");
        fclose(fp);
        return NULL;
    }

    size_t bytes_read = 0;
    if (size > 0) {
        bytes_read = fread(buffer, 1, (size_t)size, fp);
    }

    if (ferror(fp) || bytes_read != (size_t)size) {
        fprintf(stderr, "ERROR: Unable to read complete file '%s'\n", filename);
        free(buffer);
        fclose(fp);
        return NULL;
    }

    buffer[bytes_read] = '\0';
    fclose(fp);

    if (out_size != NULL) {
        *out_size = bytes_read;
    }

    return buffer;
}

int remove_comments(char *data)
{
    const char *src = data;
    char *dst = data;
    int line = 1;
    int errors = 0;

    while (*src != '\0') {
        if (*src == '"' || *src == '\'') {
            char quote = *src;
            *dst++ = *src++;

            while (*src != '\0') {
                if (*src == '\\') {
                    *dst++ = *src++;
                    if (*src != '\0') {
                        if (*src == '\n') {
                            line++;
                        }
                        *dst++ = *src++;
                    }
                } else if (*src == quote) {
                    *dst++ = *src++;
                    break;
                } else if (*src == '\n') {
                    *dst++ = *src++;
                    line++;
                    break;
                } else {
                    *dst++ = *src++;
                }
            }
        } else if (src[0] == '/' && src[1] == '/') {
            src += 2;
            while (*src != '\0' && *src != '\n' && *src != '\r') {
                src++;
            }
        } else if (src[0] == '/' && src[1] == '*') {
            int start_line = line;
            int closed = 0;
            src += 2;

            /* Separate adjacent tokens so removing a comment does not merge them. */
            if (dst > data && dst[-1] != ' ' && dst[-1] != '\t' &&
                dst[-1] != '\n' && dst[-1] != '\r') {
                *dst++ = ' ';
            }

            while (*src != '\0') {
                if (src[0] == '*' && src[1] == '/') {
                    src += 2;
                    closed = 1;
                    break;
                }
                if (*src == '\n') {
                    *dst++ = *src;
                    line++;
                }
                src++;
            }

            if (!closed) {
                fprintf(stderr, "ERROR: Unterminated multi-line comment starting at line %d\n",
                        start_line);
                errors++;
            }
        } else {
            if (*src == '\n') {
                line++;
            }
            *dst++ = *src++;
        }
    }

    *dst = '\0';
    return errors;
}

void remove_extra_spaces(char *data)
{
    const char *src = data;
    char *dst = data;
    int pending_space = 0;

    while (*src != '\0') {
        if (*src == '"' || *src == '\'') {
            char quote = *src;
            if (pending_space && dst > data && dst[-1] != '\n') {
                *dst++ = ' ';
            }
            pending_space = 0;

            /* Copy opening quote first so closing check doesn't exit immediately. */
            *dst++ = *src++;

            while (*src != '\0') {
                if (*src == '\\' && src[1] != '\0') {
                    *dst++ = *src++;
                    if (*src == '\r' && src[1] == '\n') {
                        src++;
                    }
                    *dst++ = *src++;
                } else if (*src == quote) {
                    *dst++ = *src++;
                    break;
                } else if (*src == '\r' || *src == '\n') {
                    if (*src == '\r' && src[1] == '\n') {
                        src++;
                    }
                    *dst++ = '\n';
                    src++;
                    pending_space = 0;
                    break;
                } else {
                    *dst++ = *src++;
                }
            }
        } else if (*src == ' ' || *src == '\t') {
            pending_space = 1;
            src++;
        } else if (*src == '\r' || *src == '\n') {
            if (*src == '\r' && src[1] == '\n') {
                src++;
            }
            *dst++ = '\n';
            src++;
            pending_space = 0;
        } else {
            if (pending_space && dst > data && dst[-1] != '\n') {
                *dst++ = ' ';
            }
            pending_space = 0;
            *dst++ = *src++;
        }
    }

    *dst = '\0';
}

static const char *scan_number(const char *p, TokenType *out_type)
{
    const char *start = p;
    int is_float = 0;
    int invalid = 0;

    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        p += 2;
        int hex_digits = 0;
        while (isxdigit((unsigned char)*p)) {
            hex_digits++;
            p++;
        }
        if (hex_digits == 0) {
            invalid = 1;
        }
        /* Optional integer suffixes (u/U, l/L, ll/LL). */
        int u_count = 0;
        int l_count = 0;
        while (*p == 'u' || *p == 'U' || *p == 'l' || *p == 'L') {
            if (*p == 'u' || *p == 'U') {
                u_count++;
            } else {
                l_count++;
            }
            p++;
        }
        if (u_count > 1 || l_count > 2) {
            invalid = 1;
        }
        if (is_ident_char((unsigned char)*p) || *p == '.') {
            invalid = 1;
            while (is_ident_char((unsigned char)*p) || *p == '.') {
                p++;
            }
        }
        *out_type = invalid ? TOKEN_INVALID_CONSTANT : TOKEN_INTEGER_CONSTANT;
        return p;
    }

    if (p[0] == '0' && (p[1] == 'b' || p[1] == 'B')) {
        p += 2;
        int bin_digits = 0;
        while (*p == '0' || *p == '1') {
            bin_digits++;
            p++;
        }
        if (bin_digits == 0) {
            invalid = 1;
        }
        int u_count = 0;
        int l_count = 0;
        while (*p == 'u' || *p == 'U' || *p == 'l' || *p == 'L') {
            if (*p == 'u' || *p == 'U') {
                u_count++;
            } else {
                l_count++;
            }
            p++;
        }
        if (u_count > 1 || l_count > 2) {
            invalid = 1;
        }
        if (is_ident_char((unsigned char)*p) || *p == '.') {
            invalid = 1;
            while (is_ident_char((unsigned char)*p) || *p == '.') {
                p++;
            }
        }
        *out_type = invalid ? TOKEN_INVALID_CONSTANT : TOKEN_INTEGER_CONSTANT;
        return p;
    }

    int dot_count = 0;
    int has_octal_invalid = 0;
    int int_digits = 0;

    while (isdigit((unsigned char)*p) || *p == '.') {
        if (*p == '.') {
            dot_count++;
            if (dot_count > 1) {
                invalid = 1;
            }
        } else {
            if (dot_count == 0) {
                int_digits++;
                if (*start == '0' && (*p == '8' || *p == '9')) {
                    has_octal_invalid = 1;
                }
            }
        }
        p++;
    }

    if (dot_count == 1) {
        is_float = 1;
    }

    /* Optional scientific exponent (e/E [+/-] digits). */
    if (*p == 'e' || *p == 'E') {
        is_float = 1;
        p++;
        if (*p == '+' || *p == '-') {
            p++;
        }
        int exp_digits = 0;
        while (isdigit((unsigned char)*p)) {
            exp_digits++;
            p++;
        }
        if (exp_digits == 0) {
            invalid = 1;
        }
    }

    if (!is_float && int_digits > 1 && *start == '0' && has_octal_invalid) {
        invalid = 1;
    }

    /* Optional numeric suffixes. */
    if (is_float) {
        if (*p == 'f' || *p == 'F' || *p == 'l' || *p == 'L') {
            p++;
        }
    } else {
        int u_count = 0;
        int l_count = 0;
        while (*p == 'u' || *p == 'U' || *p == 'l' || *p == 'L') {
            if (*p == 'u' || *p == 'U') {
                u_count++;
            } else {
                l_count++;
            }
            p++;
        }
        if (u_count > 1 || l_count > 2) {
            invalid = 1;
        }
    }

    if (is_ident_char((unsigned char)*p) || *p == '.') {
        invalid = 1;
        while (is_ident_char((unsigned char)*p) || *p == '.') {
            p++;
        }
    }

    if (invalid) {
        *out_type = TOKEN_INVALID_CONSTANT;
    } else if (is_float) {
        *out_type = TOKEN_FLOATING_CONSTANT;
    } else {
        *out_type = TOKEN_INTEGER_CONSTANT;
    }

    return p;
}

int tokenize(const char *data, TokenList *tokens)
{
    const char *p = data;
    int line_count = 1;
    int error_count = 0;
    DelimStack stack = { NULL, NULL, 0, 0 };

    while (*p != '\0') {
        unsigned char ch = (unsigned char)*p;

        if (is_ident_start(ch)) {
            const char *start = p;
            int start_line = line_count;
            while (is_ident_char((unsigned char)*p)) {
                p++;
            }

            size_t len = (size_t)(p - start);
            char *word = copy_lexeme(start, len);
            if (word == NULL) {
                fprintf(stderr, "ERROR: Out of memory during identifier scan\n");
                error_count++;
                break;
            }

            TokenType type = is_keyword(word) ? TOKEN_KEYWORD : TOKEN_IDENTIFIER;
            free(word);

            if (!token_list_push(tokens, type, start, len, start_line)) {
                error_count++;
                break;
            }
        } else if (isdigit(ch) || (ch == '.' && isdigit((unsigned char)p[1]))) {
            const char *start = p;
            int start_line = line_count;
            TokenType type = TOKEN_INTEGER_CONSTANT;
            p = scan_number(p, &type);

            if (type == TOKEN_INVALID_CONSTANT) {
                error_count++;
            }
            if (!token_list_push(tokens, type, start, (size_t)(p - start), start_line)) {
                error_count++;
                break;
            }
        } else if (ch == '"') {
            const char *start = p;
            int start_line = line_count;
            int closed = 0;
            p++;

            while (*p != '\0' && *p != '\n') {
                if (*p == '\\') {
                    p++;
                    if (*p == '\n') {
                        line_count++;
                        p++;
                    } else if (*p != '\0') {
                        p++;
                    }
                } else if (*p == '"') {
                    p++;
                    closed = 1;
                    break;
                } else {
                    p++;
                }
            }

            TokenType type = closed ? TOKEN_STRING_LITERAL : TOKEN_INVALID_STRING;
            if (!closed) {
                error_count++;
            }
            if (!token_list_push(tokens, type, start, (size_t)(p - start), start_line)) {
                error_count++;
                break;
            }
        } else if (ch == '\'') {
            const char *start = p;
            int start_line = line_count;
            int char_count = 0;
            int invalid_escape = 0;
            p++;

            while (*p != '\0' && *p != '\'' && *p != '\n') {
                if (*p == '\\') {
                    p++;
                    if (*p == 'x') {
                        p++;
                        int hex_count = 0;
                        while (isxdigit((unsigned char)*p)) {
                            hex_count++;
                            p++;
                        }
                        if (hex_count == 0) {
                            invalid_escape = 1;
                        }
                        char_count++;
                    } else if (*p >= '0' && *p <= '7') {
                        int oct_count = 0;
                        while (*p >= '0' && *p <= '7' && oct_count < 3) {
                            oct_count++;
                            p++;
                        }
                        char_count++;
                    } else if (*p != '\0' && *p != '\n') {
                        p++;
                        char_count++;
                    } else {
                        invalid_escape = 1;
                    }
                } else {
                    p++;
                    char_count++;
                }
            }

            int closed = 0;
            if (*p == '\'') {
                p++;
                closed = 1;
            }

            int valid = closed && !invalid_escape && char_count == 1;
            if (!valid) {
                error_count++;
            }
            if (!token_list_push(tokens,
                                 valid ? TOKEN_CHAR_LITERAL : TOKEN_INVALID_CHAR,
                                 start, (size_t)(p - start), start_line)) {
                error_count++;
                break;
            }
        } else if (ch == '#') {
            const char *start = p;
            int start_line = line_count;

            while (*p != '\0' && *p != '\n') {
                if (*p == '\\' && p[1] == '\n') {
                    p += 2;
                    line_count++;
                    continue;
                }
                p++;
            }

            if (!token_list_push(tokens, TOKEN_PREPROCESSOR, start, (size_t)(p - start), start_line)) {
                error_count++;
                break;
            }
        } else if (is_single_operator((char)ch)) {
            size_t match_len = 0;
            for (size_t j = 0; j < MULTI_OPERATOR_COUNT; j++) {
                size_t len = strlen(MULTI_OPERATORS[j]);
                if (strncmp(p, MULTI_OPERATORS[j], len) == 0) {
                    match_len = len;
                    break;
                }
            }

            if (match_len == 0) {
                match_len = 1;
            }

            if (!token_list_push(tokens, TOKEN_OPERATOR, p, match_len, line_count)) {
                error_count++;
                break;
            }
            p += match_len;
        } else if (is_special_symbol((char)ch)) {
            if (!token_list_push(tokens, TOKEN_SPECIAL_SYMBOL, p, 1, line_count)) {
                error_count++;
                break;
            }

            if (ch == '(' || ch == '{' || ch == '[') {
                if (!delim_stack_push(&stack, (char)ch, line_count)) {
                    fprintf(stderr, "ERROR: Out of memory for delimiter stack\n");
                    error_count++;
                    break;
                }
            } else if (ch == ')' || ch == '}' || ch == ']') {
                if (ch == '}') {
                    error_count += check_missing_semicolon(data, (size_t)(p - data), line_count);
                }

                if (stack.top == 0) {
                    fprintf(stderr, "ERROR: Extra closing delimiter '%c' at line %d\n",
                            (char)ch, line_count);
                    error_count++;
                } else {
                    char open = stack.ch[stack.top - 1];
                    if ((open == '(' && ch == ')') ||
                        (open == '{' && ch == '}') ||
                        (open == '[' && ch == ']')) {
                        stack.top--;
                    } else {
                        fprintf(stderr, "ERROR: Mismatched delimiter '%c' at line %d (expected match for '%c' from line %d)\n",
                                (char)ch, line_count, open, stack.line[stack.top - 1]);
                        stack.top--;
                        error_count++;
                    }
                }
            }

            p++;
        } else if (ch == '\n') {
            error_count += check_missing_semicolon(data, (size_t)(p - data), line_count);
            line_count++;
            p++;
        } else if (isspace(ch)) {
            p++;
        } else {
            error_count++;
            if (!token_list_push(tokens, TOKEN_UNKNOWN, p, 1, line_count)) {
                break;
            }
            p++;
        }
    }

    /* Check the last line if the file does not end with a newline. */
    if (p > data && p[-1] != '\n') {
        error_count += check_missing_semicolon(data, (size_t)(p - data), line_count);
    }

    while (stack.top > 0) {
        stack.top--;
        char open = stack.ch[stack.top];
        char expected = open == '(' ? ')' : (open == '{' ? '}' : ']');
        fprintf(stderr, "ERROR: Missing '%c' for '%c' opened at line %d\n",
                expected, open, stack.line[stack.top]);
        error_count++;
    }

    delim_stack_free(&stack);
    return error_count;
}

void print_tokens(const TokenList *tokens)
{
    printf("\n");
    printf("-------------------------------------------------------------------------\n");
    printf("%-25s %-30s %10s\n", "LEXEME", "TOKEN", "LINE NO.");
    printf("-------------------------------------------------------------------------\n");

    for (size_t i = 0; i < tokens->count; i++) {
        printf("%-25s %-30s %10d\n",
               tokens->items[i].lexeme,
               token_type_name(tokens->items[i].type),
               tokens->items[i].line);
    }

    printf("-------------------------------------------------------------------------\n");
}

void print_summary(const TokenList *tokens, int error_count)
{
    size_t counts[TOKEN_TYPE_COUNT];
    for (size_t i = 0; i < (size_t)TOKEN_TYPE_COUNT; i++) {
        counts[i] = 0;
    }

    for (size_t i = 0; i < tokens->count; i++) {
        unsigned int idx = (unsigned int)tokens->items[i].type;
        if (idx < (unsigned int)TOKEN_TYPE_COUNT) {
            counts[idx]++;
        }
    }

    printf("\n------- TOKEN SUMMARY -------\n");
    for (size_t i = 0; i < (size_t)TOKEN_TYPE_COUNT; i++) {
        if (counts[i] > 0) {
            printf("%-26s: %lu\n", token_type_name((TokenType)i), (unsigned long)counts[i]);
        }
    }
    printf("-------------------------------------------------------------------------\n");
    printf("Total tokens : %lu\n", (unsigned long)tokens->count);
    printf("Total errors : %d\n", error_count);
}

int check_missing_semicolon(const char *data, size_t pos, int line_count)
{
    if (pos == 0) {
        return 0;
    }

    size_t i = pos;
    while (i > 0) {
        char prev = data[i - 1];
        if (prev == ' ' || prev == '\t' || prev == '\r') {
            i--;
        } else {
            break;
        }
    }

    /* Empty line. */
    if (i == 0 || data[i - 1] == '\n') {
        return 0;
    }

    char last = data[i - 1];
    /* Valid statement endings or line continuations / wrapped expressions. */
    if (last == ';' || last == '{' || last == '}' || last == ':' ||
        last == ')' || last == ',' || last == '\\' || last == '+' ||
        last == '-' || last == '*' || last == '/' || last == '%' ||
        last == '=' || last == '&' || last == '|' || last == '^' ||
        last == '<' || last == '>' || last == '?') {
        return 0;
    }

    size_t start = i - 1;
    while (start > 0 && data[start - 1] != '\n') {
        start--;
    }
    while (data[start] == ' ' || data[start] == '\t') {
        start++;
    }

    /* Ignore preprocessor directives. */
    if (data[start] == '#') {
        return 0;
    }

    /* Ignore control-flow headers (matching full keywords only). */
    const char *line_start = &data[start];
    if (matches_keyword_word(line_start, "if") ||
        matches_keyword_word(line_start, "else") ||
        matches_keyword_word(line_start, "for") ||
        matches_keyword_word(line_start, "while") ||
        matches_keyword_word(line_start, "do") ||
        matches_keyword_word(line_start, "switch") ||
        matches_keyword_word(line_start, "case") ||
        matches_keyword_word(line_start, "default")) {
        return 0;
    }

    fprintf(stderr, "ERROR: Missing ';' at line %d\n", line_count);
    return 1;
}

void symbol_table_init(SymbolTable *table)
{
    table->entries = NULL;
    table->count = 0;
    table->capacity = 0;
}

int symbol_table_build(SymbolTable *table, const TokenList *tokens)
{
    for (size_t i = 0; i < tokens->count; i++) {
        if (tokens->items[i].type != TOKEN_IDENTIFIER) {
            continue;
        }

        const char *name = tokens->items[i].lexeme;
        int is_func = (i + 1 < tokens->count &&
                       tokens->items[i + 1].type == TOKEN_SPECIAL_SYMBOL &&
                       strcmp(tokens->items[i + 1].lexeme, "(") == 0);

        size_t found_idx = table->count;
        for (size_t j = 0; j < table->count; j++) {
            if (strcmp(table->entries[j].name, name) == 0) {
                found_idx = j;
                break;
            }
        }

        if (found_idx < table->count) {
            table->entries[found_idx].count++;
            if (is_func) {
                table->entries[found_idx].kind = "function";
            }
        } else {
            if (table->count == table->capacity) {
                size_t new_cap = table->capacity == 0 ? 16 : table->capacity * 2;
                SymbolEntry *new_entries = realloc(table->entries,
                                                   new_cap * sizeof(*new_entries));
                if (new_entries == NULL) {
                    fprintf(stderr, "ERROR: Out of memory while building symbol table\n");
                    return 0;
                }
                table->entries = new_entries;
                table->capacity = new_cap;
            }

            char *copy = copy_lexeme(name, strlen(name));
            if (copy == NULL) {
                fprintf(stderr, "ERROR: Out of memory while copying symbol name\n");
                return 0;
            }

            table->entries[table->count].name = copy;
            table->entries[table->count].kind = is_func ? "function" : "identifier";
            table->entries[table->count].first_line = tokens->items[i].line;
            table->entries[table->count].count = 1;
            table->count++;
        }
    }

    return 1;
}

void symbol_table_print(const SymbolTable *table)
{
    printf("\n------- SYMBOL TABLE (%lu unique identifiers) -------\n",
           (unsigned long)table->count);
    if (table->count == 0) {
        printf("No identifiers found.\n");
        printf("-------------------------------------------------------------------------\n");
        return;
    }

    printf("-------------------------------------------------------------------------\n");
    printf("%-25s %-15s %12s %10s\n", "NAME", "KIND", "FIRST LINE", "COUNT");
    printf("-------------------------------------------------------------------------\n");

    for (size_t i = 0; i < table->count; i++) {
        printf("%-25s %-15s %12d %10lu\n",
               table->entries[i].name,
               table->entries[i].kind,
               table->entries[i].first_line,
               (unsigned long)table->entries[i].count);
    }

    printf("-------------------------------------------------------------------------\n");
}

void symbol_table_free(SymbolTable *table)
{
    for (size_t i = 0; i < table->count; i++) {
        free(table->entries[i].name);
    }
    free(table->entries);
    table->entries = NULL;
    table->count = 0;
    table->capacity = 0;
}
