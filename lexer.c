#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lexer.h"

/* ---------- Lookup tables ---------- */

static const char *const KEYWORDS[] = {
    "auto", "break", "case", "char", "const", "continue", "default", "do",
    "double", "else", "enum", "extern", "float", "for", "goto", "if",
    "int", "long", "register", "return", "short", "signed", "sizeof", "static",
    "struct", "switch", "typedef", "union", "unsigned", "void", "volatile", "while"
};
static const size_t NUM_KEYWORDS = sizeof(KEYWORDS) / sizeof(KEYWORDS[0]);

/* Multi-char operators: 3-char first so <<= matches before <<. */
static const char *const MULTI_OPS[] = {
    "<<=", ">>=",
    "++", "--", "+=", "-=", "*=", "/=", "%=",
    "==", "!=", ">=", "<=", "&&", "||",
    "<<", ">>", "&=", "|=", "^=", "->"
};
static const size_t NUM_MULTI_OPS = sizeof(MULTI_OPS) / sizeof(MULTI_OPS[0]);

static const char SINGLE_OPS[] = "+-*/%=><&|^~!?:.";
static const char SYMBOLS[]    = "(){}[];,";

/* ---------- Small helper functions ---------- */

static const char *token_name(TokenType t)
{
    static const char *const NAMES[TOK_COUNT] = {
        "KEYWORD", "IDENTIFIER", "INTEGER CONSTANT", "FLOATING CONSTANT",
        "STRING LITERAL", "CHARACTER LITERAL", "OPERATOR", "SPECIAL SYMBOL",
        "PREPROCESSOR DIRECTIVE", "INVALID CONSTANT", "INVALID STRING LITERAL",
        "INVALID CHAR LITERAL", "UNKNOWN TOKEN"
    };
    return (unsigned int)t < (unsigned int)TOK_COUNT ? NAMES[t] : "UNKNOWN TOKEN";
}

static char *copy_slice(const char *start, size_t len)
{
    char *s = malloc(len + 1);
    if (!s) {
        return NULL;
    }
    if (len > 0) {
        memcpy(s, start, len);
    }
    s[len] = '\0';
    return s;
}

static int is_keyword(const char *word, size_t len)
{
    for (size_t i = 0; i < NUM_KEYWORDS; i++) {
        if (strlen(KEYWORDS[i]) == len && strncmp(word, KEYWORDS[i], len) == 0) {
            return 1;
        }
    }
    return 0;
}

static int is_word_char(unsigned char c)
{
    return isalnum(c) || c == '_';
}

/* Add a token to the growable TokenList (doubles capacity when full). */
static int push_token(TokenList *list, TokenType type, const char *start, size_t len, int line)
{
    if (list->count == list->capacity) {
        size_t new_cap = list->capacity == 0 ? 64 : list->capacity * 2;
        Token *tmp = realloc(list->items, new_cap * sizeof(*tmp));
        if (!tmp) {
            fprintf(stderr, "ERROR: Out of memory\n");
            return 0;
        }
        list->items = tmp;
        list->capacity = new_cap;
    }
    char *lexeme = copy_slice(start, len);
    if (!lexeme) {
        fprintf(stderr, "ERROR: Out of memory\n");
        return 0;
    }
    list->items[list->count].type = type;
    list->items[list->count].lexeme = lexeme;
    list->items[list->count].line = line;
    list->count++;
    return 1;
}

/* Simple dynamic stack for checking (), {}, [] delimiters. */
typedef struct {
    char *ch;
    int *line;
    size_t top;
    size_t cap;
} Stack;

static int stack_push(Stack *s, char c, int line)
{
    if (s->top == s->cap) {
        size_t new_cap = s->cap == 0 ? 16 : s->cap * 2;
        char *nc = realloc(s->ch, new_cap * sizeof(*nc));
        if (!nc) {
            return 0;
        }
        s->ch = nc;
        int *nl = realloc(s->line, new_cap * sizeof(*nl));
        if (!nl) {
            return 0;
        }
        s->line = nl;
        s->cap = new_cap;
    }
    s->ch[s->top] = c;
    s->line[s->top] = line;
    s->top++;
    return 1;
}

/* ---------- 1. File validation and reading ---------- */

int is_valid_c_file(const char *filename)
{
    if (!filename || !filename[0]) {
        return 0;
    }
    const char *base = filename;
    const char *s1 = strrchr(filename, '/');
    const char *s2 = strrchr(filename, '\\');
    if (s1 && s1 >= base) {
        base = s1 + 1;
    }
    if (s2 && s2 >= base) {
        base = s2 + 1;
    }
    const char *ext = strrchr(base, '.');
    return ext != NULL && ext != base && strcmp(ext, ".c") == 0;
}

char *read_file(const char *filename, size_t *out_size)
{
    /* Binary mode ("rb") avoids Windows CRLF size mismatch with ftell(). */
    FILE *fp = fopen(filename, "rb");
    if (!fp) {
        fprintf(stderr, "ERROR: Unable to open '%s'\n", filename);
        return NULL;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return NULL;
    }
    long len = ftell(fp);
    if (len < 0) {
        fclose(fp);
        return NULL;
    }
    rewind(fp);

    char *buf = malloc((size_t)len + 1);
    if (!buf) {
        fprintf(stderr, "ERROR: Memory allocation failed\n");
        fclose(fp);
        return NULL;
    }
    size_t got = len > 0 ? fread(buf, 1, (size_t)len, fp) : 0;
    if (ferror(fp) || got != (size_t)len) {
        fprintf(stderr, "ERROR: Failed to read '%s'\n", filename);
        free(buf);
        fclose(fp);
        return NULL;
    }
    buf[got] = '\0';
    fclose(fp);

    if (out_size) {
        *out_size = got;
    }
    return buf;
}

/* ---------- 2. In-place comment & space removal (two pointers) ---------- */

/* Copy a "..." or '...' literal verbatim, respecting backslash escapes. */
static void copy_quoted(const char **src, char **dst, int *line)
{
    char quote = **src;
    *(*dst)++ = *(*src)++;          /* copy opening quote first */

    while (**src != '\0') {
        if (**src == '\\' && (*src)[1] != '\0') {
            *(*dst)++ = *(*src)++;
            if (**src == '\r' && (*src)[1] == '\n') {
                (*src)++;
            }
            if (**src == '\n' && line) {
                (*line)++;
            }
            *(*dst)++ = *(*src)++;
        } else if (**src == quote) {
            *(*dst)++ = *(*src)++;
            break;
        } else if (**src == '\r' || **src == '\n') {
            if (**src == '\r' && (*src)[1] == '\n') {
                (*src)++;
            }
            *(*dst)++ = '\n';
            (*src)++;
            if (line) {
                (*line)++;
            }
            break;                  /* unclosed literal stops at newline */
        } else {
            *(*dst)++ = *(*src)++;
        }
    }
}

int remove_comments(char *code)
{
    const char *src = code;
    char *dst = code;
    int line = 1;
    int errors = 0;

    while (*src != '\0') {
        if (*src == '"' || *src == '\'') {
            copy_quoted(&src, &dst, &line);
        } else if (src[0] == '/' && src[1] == '/') {
            /* Single-line comment: skip until newline. */
            src += 2;
            while (*src != '\0' && *src != '\n' && *src != '\r') {
                src++;
            }
        } else if (src[0] == '/' && src[1] == '*') {
            /* Multi-line comment: emit one space so tokens don't merge. */
            int start_line = line;
            int closed = 0;
            src += 2;
            if (dst > code && dst[-1] != ' ' && dst[-1] != '\t' && dst[-1] != '\n') {
                *dst++ = ' ';
            }
            while (*src != '\0') {
                if (src[0] == '*' && src[1] == '/') {
                    src += 2;
                    closed = 1;
                    break;
                }
                if (*src == '\n') {
                    *dst++ = '\n';  /* keep newlines for accurate line numbers */
                    line++;
                }
                src++;
            }
            if (!closed) {
                fprintf(stderr, "ERROR: Unterminated comment at line %d\n", start_line);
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

void remove_extra_spaces(char *code)
{
    const char *src = code;
    char *dst = code;
    int pending_space = 0;

    while (*src != '\0') {
        if (*src == '"' || *src == '\'') {
            if (pending_space && dst > code && dst[-1] != '\n') {
                *dst++ = ' ';
            }
            pending_space = 0;
            copy_quoted(&src, &dst, NULL);
        } else if (*src == ' ' || *src == '\t') {
            pending_space = 1;
            src++;
        } else if (*src == '\r' || *src == '\n') {
            if (*src == '\r' && src[1] == '\n') {
                src++;              /* turn CRLF into single LF */
            }
            *dst++ = '\n';
            src++;
            pending_space = 0;
        } else {
            if (pending_space && dst > code && dst[-1] != '\n') {
                *dst++ = ' ';
            }
            pending_space = 0;
            *dst++ = *src++;
        }
    }
    *dst = '\0';
}

/* ---------- 3. Number scanner & missing-semicolon check ---------- */

static const char *scan_number(const char *p, TokenType *type)
{
    const char *start = p;
    int is_float = 0;
    int invalid = 0;

    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
        /* Hex literal: 0x1A */
        p += 2;
        if (!isxdigit((unsigned char)*p)) {
            invalid = 1;
        }
        while (isxdigit((unsigned char)*p)) {
            p++;
        }
    } else if (p[0] == '0' && (p[1] == 'b' || p[1] == 'B')) {
        /* Binary literal: 0b1010 */
        p += 2;
        if (*p != '0' && *p != '1') {
            invalid = 1;
        }
        while (*p == '0' || *p == '1') {
            p++;
        }
    } else {
        /* Decimal, octal, or floating-point literal */
        int dots = 0, int_digits = 0, bad_octal = 0;
        while (isdigit((unsigned char)*p) || *p == '.') {
            if (*p == '.') {
                dots++;
                if (dots > 1) {
                    invalid = 1;
                }
            } else if (dots == 0) {
                int_digits++;
                if (*start == '0' && (*p == '8' || *p == '9')) {
                    bad_octal = 1;
                }
            }
            p++;
        }
        is_float = (dots == 1);

        if (*p == 'e' || *p == 'E') {
            is_float = 1;
            p++;
            if (*p == '+' || *p == '-') {
                p++;
            }
            if (!isdigit((unsigned char)*p)) {
                invalid = 1;
            }
            while (isdigit((unsigned char)*p)) {
                p++;
            }
        }
        if (!is_float && int_digits > 1 && *start == '0' && bad_octal) {
            invalid = 1;
        }
    }

    /* Optional suffix: f/F/l/L for floats, u/U and up to two l/L for ints. */
    if (is_float) {
        if (*p == 'f' || *p == 'F' || *p == 'l' || *p == 'L') {
            p++;
        }
    } else {
        int u = 0, l = 0;
        while (*p == 'u' || *p == 'U' || *p == 'l' || *p == 'L') {
            if (*p == 'u' || *p == 'U') {
                u++;
            } else {
                l++;
            }
            p++;
        }
        if (u > 1 || l > 2) {
            invalid = 1;
        }
    }

    /* Trailing junk like "12abc" or "12.3.4" makes the constant invalid. */
    if (is_word_char((unsigned char)*p) || *p == '.') {
        invalid = 1;
        while (is_word_char((unsigned char)*p) || *p == '.') {
            p++;
        }
    }

    *type = invalid ? TOK_INVALID_NUM : (is_float ? TOK_FLOAT : TOK_INT);
    return p;
}

static int is_ctrl_keyword(const char *s, const char *kw)
{
    size_t len = strlen(kw);
    return strncmp(s, kw, len) == 0 && !is_word_char((unsigned char)s[len]);
}

static int check_semicolon(const char *code, size_t pos, int line)
{
    size_t i = pos;
    while (i > 0 && (code[i - 1] == ' ' || code[i - 1] == '\t' || code[i - 1] == '\r')) {
        i--;
    }
    if (i == 0 || code[i - 1] == '\n') {
        return 0;                   /* empty line */
    }
    if (strchr(";{}:),\\+-*/%=&|^<>?", code[i - 1]) != NULL) {
        return 0;                   /* valid line ending */
    }

    size_t start = i - 1;
    while (start > 0 && code[start - 1] != '\n') {
        start--;
    }
    while (code[start] == ' ' || code[start] == '\t') {
        start++;
    }
    const char *s = &code[start];
    if (*s == '#' || is_ctrl_keyword(s, "if") || is_ctrl_keyword(s, "else") ||
        is_ctrl_keyword(s, "for") || is_ctrl_keyword(s, "while") ||
        is_ctrl_keyword(s, "do") || is_ctrl_keyword(s, "switch") ||
        is_ctrl_keyword(s, "case") || is_ctrl_keyword(s, "default")) {
        return 0;
    }

    fprintf(stderr, "ERROR: Missing ';' at line %d\n", line);
    return 1;
}

/* ---------- 4. Main tokenizer ---------- */

int tokenize(const char *code, TokenList *tokens)
{
    const char *p = code;
    int line = 1;
    int errors = 0;
    Stack stack = { NULL, NULL, 0, 0 };

    while (*p != '\0') {
        unsigned char c = (unsigned char)*p;

        if (isalpha(c) || c == '_') {
            /* Keyword or Identifier */
            const char *start = p;
            while (is_word_char((unsigned char)*p)) {
                p++;
            }
            size_t len = (size_t)(p - start);
            TokenType t = is_keyword(start, len) ? TOK_KEYWORD : TOK_IDENTIFIER;
            if (!push_token(tokens, t, start, len, line)) {
                errors++;
                break;
            }
        } else if (isdigit(c) || (c == '.' && isdigit((unsigned char)p[1]))) {
            /* Numeric constant */
            const char *start = p;
            TokenType t = TOK_INT;
            p = scan_number(p, &t);
            if (t == TOK_INVALID_NUM) {
                errors++;
            }
            if (!push_token(tokens, t, start, (size_t)(p - start), line)) {
                errors++;
                break;
            }
        } else if (c == '"') {
            /* String literal */
            const char *start = p++;
            int start_line = line, closed = 0;
            while (*p != '\0' && *p != '\n') {
                if (*p == '\\' && p[1] != '\0') {
                    if (p[1] == '\n') {
                        line++;
                    }
                    p += 2;
                } else if (*p == '"') {
                    p++;
                    closed = 1;
                    break;
                } else {
                    p++;
                }
            }
            if (!closed) {
                errors++;
            }
            if (!push_token(tokens, closed ? TOK_STRING : TOK_INVALID_STR,
                            start, (size_t)(p - start), start_line)) {
                errors++;
                break;
            }
        } else if (c == '\'') {
            /* Character literal */
            const char *start = p++;
            int chars = 0, closed = 0, bad_esc = 0;
            while (*p != '\0' && *p != '\'' && *p != '\n') {
                if (*p == '\\') {
                    p++;
                    if (*p == 'x') {
                        p++;
                        int n = 0;
                        while (isxdigit((unsigned char)*p)) {
                            p++;
                            n++;
                        }
                        if (n == 0) {
                            bad_esc = 1;
                        }
                    } else if (*p >= '0' && *p <= '7') {
                        for (int n = 0; n < 3 && *p >= '0' && *p <= '7'; n++) {
                            p++;
                        }
                    } else if (*p != '\0' && *p != '\n') {
                        p++;
                    } else {
                        bad_esc = 1;
                    }
                    chars++;
                } else {
                    p++;
                    chars++;
                }
            }
            if (*p == '\'') {
                p++;
                closed = 1;
            }
            int ok = closed && !bad_esc && chars == 1;
            if (!ok) {
                errors++;
            }
            if (!push_token(tokens, ok ? TOK_CHAR : TOK_INVALID_CHAR,
                            start, (size_t)(p - start), line)) {
                errors++;
                break;
            }
        } else if (c == '#') {
            /* Preprocessor directive (supports trailing '\' continuation). */
            const char *start = p;
            int start_line = line;
            while (*p != '\0' && *p != '\n') {
                if (*p == '\\' && p[1] == '\n') {
                    p += 2;
                    line++;
                } else {
                    p++;
                }
            }
            if (!push_token(tokens, TOK_PREPROCESSOR, start, (size_t)(p - start), start_line)) {
                errors++;
                break;
            }
        } else if (strchr(SINGLE_OPS, (char)c) != NULL) {
            /* Operator: match longest multi-char operator first. */
            size_t len = 1;
            for (size_t i = 0; i < NUM_MULTI_OPS; i++) {
                size_t mlen = strlen(MULTI_OPS[i]);
                if (strncmp(p, MULTI_OPS[i], mlen) == 0) {
                    len = mlen;
                    break;
                }
            }
            if (!push_token(tokens, TOK_OPERATOR, p, len, line)) {
                errors++;
                break;
            }
            p += len;
        } else if (strchr(SYMBOLS, (char)c) != NULL) {
            /* Special symbol + delimiter matching */
            if (!push_token(tokens, TOK_SYMBOL, p, 1, line)) {
                errors++;
                break;
            }
            if (c == '(' || c == '{' || c == '[') {
                if (!stack_push(&stack, (char)c, line)) {
                    errors++;
                    break;
                }
            } else if (c == ')' || c == '}' || c == ']') {
                if (c == '}') {
                    errors += check_semicolon(code, (size_t)(p - code), line);
                }
                if (stack.top == 0) {
                    fprintf(stderr, "ERROR: Extra closing delimiter '%c' at line %d\n",
                            (char)c, line);
                    errors++;
                } else {
                    char open = stack.ch[stack.top - 1];
                    int open_line = stack.line[stack.top - 1];
                    stack.top--;
                    if (!((open == '(' && c == ')') ||
                          (open == '{' && c == '}') ||
                          (open == '[' && c == ']'))) {
                        fprintf(stderr,
                                "ERROR: Mismatched delimiter '%c' at line %d (expected match for '%c' from line %d)\n",
                                (char)c, line, open, open_line);
                        errors++;
                    }
                }
            }
            p++;
        } else if (c == '\n') {
            errors += check_semicolon(code, (size_t)(p - code), line);
            line++;
            p++;
        } else if (isspace(c)) {
            p++;
        } else {
            errors++;
            if (!push_token(tokens, TOK_UNKNOWN, p, 1, line)) {
                break;
            }
            p++;
        }
    }

    /* Check last line if file didn't end with newline. */
    if (p > code && p[-1] != '\n') {
        errors += check_semicolon(code, (size_t)(p - code), line);
    }

    /* Report any unclosed opening delimiters. */
    while (stack.top > 0) {
        stack.top--;
        char open = stack.ch[stack.top];
        char need = open == '(' ? ')' : (open == '{' ? '}' : ']');
        fprintf(stderr, "ERROR: Missing '%c' for '%c' opened at line %d\n",
                need, open, stack.line[stack.top]);
        errors++;
    }

    free(stack.ch);
    free(stack.line);
    return errors;
}

/* ---------- 5. Symbol table ---------- */

int build_symbol_table(SymbolTable *table, const TokenList *tokens)
{
    for (size_t i = 0; i < tokens->count; i++) {
        if (tokens->items[i].type != TOK_IDENTIFIER) {
            continue;
        }
        const char *name = tokens->items[i].lexeme;
        int is_func = (i + 1 < tokens->count &&
                       tokens->items[i + 1].type == TOK_SYMBOL &&
                       strcmp(tokens->items[i + 1].lexeme, "(") == 0);

        /* If already in table, just update count (and kind if function). */
        size_t j = 0;
        while (j < table->count && strcmp(table->items[j].name, name) != 0) {
            j++;
        }
        if (j < table->count) {
            table->items[j].count++;
            if (is_func) {
                table->items[j].kind = "function";
            }
            continue;
        }

        /* Otherwise grow table if full and insert new symbol. */
        if (table->count == table->capacity) {
            size_t new_cap = table->capacity == 0 ? 16 : table->capacity * 2;
            Symbol *tmp = realloc(table->items, new_cap * sizeof(*tmp));
            if (!tmp) {
                fprintf(stderr, "ERROR: Out of memory\n");
                return 0;
            }
            table->items = tmp;
            table->capacity = new_cap;
        }
        char *copy = copy_slice(name, strlen(name));
        if (!copy) {
            fprintf(stderr, "ERROR: Out of memory\n");
            return 0;
        }
        table->items[table->count].name = copy;
        table->items[table->count].kind = is_func ? "function" : "identifier";
        table->items[table->count].first_line = tokens->items[i].line;
        table->items[table->count].count = 1;
        table->count++;
    }
    return 1;
}

/* ---------- 6. Printing & memory cleanup ---------- */

void print_tokens(const TokenList *tokens)
{
    printf("\n-------------------------------------------------------------------------\n");
    printf("%-25s %-30s %10s\n", "LEXEME", "TOKEN", "LINE NO.");
    printf("-------------------------------------------------------------------------\n");
    for (size_t i = 0; i < tokens->count; i++) {
        printf("%-25s %-30s %10d\n",
               tokens->items[i].lexeme,
               token_name(tokens->items[i].type),
               tokens->items[i].line);
    }
    printf("-------------------------------------------------------------------------\n");
}

void print_summary(const TokenList *tokens, int errors)
{
    size_t counts[TOK_COUNT] = { 0 };
    for (size_t i = 0; i < tokens->count; i++) {
        unsigned int idx = (unsigned int)tokens->items[i].type;
        if (idx < (unsigned int)TOK_COUNT) {
            counts[idx]++;
        }
    }
    printf("\n------- TOKEN SUMMARY -------\n");
    for (size_t i = 0; i < (size_t)TOK_COUNT; i++) {
        if (counts[i] > 0) {
            printf("%-26s: %lu\n", token_name((TokenType)i), (unsigned long)counts[i]);
        }
    }
    printf("-------------------------------------------------------------------------\n");
    printf("Total tokens : %lu\n", (unsigned long)tokens->count);
    printf("Total errors : %d\n", errors);
}

void print_symbol_table(const SymbolTable *table)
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
               table->items[i].name,
               table->items[i].kind,
               table->items[i].first_line,
               (unsigned long)table->items[i].count);
    }
    printf("-------------------------------------------------------------------------\n");
}

void free_tokens(TokenList *tokens)
{
    for (size_t i = 0; i < tokens->count; i++) {
        free(tokens->items[i].lexeme);
    }
    free(tokens->items);
    tokens->items = NULL;
    tokens->count = 0;
    tokens->capacity = 0;
}

void free_symbol_table(SymbolTable *table)
{
    for (size_t i = 0; i < table->count; i++) {
        free(table->items[i].name);
    }
    free(table->items);
    table->items = NULL;
    table->count = 0;
    table->capacity = 0;
}
