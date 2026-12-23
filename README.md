# Lexical Analyzer Using C

A C lexical analyzer built with standard C11 (`gcc`), file handling, pointers, dynamic memory allocation, and string processing. It reads a `.c` source file, removes single-line and multi-line comments while preserving line numbers, normalizes extra whitespace, classifies tokens, and reports basic lexical/delimiter/semicolon errors.

## Features

- **File Validation & Handling:** Validates `.c` input filenames via command-line arguments and reads the complete source file in binary mode (`fopen`, `fseek`, `ftell`, `fread`, `fclose`) so both LF and CRLF line endings work consistently.
- **Dynamic Memory Allocation:** Allocates the source buffer (`malloc`), token list (`malloc`/`realloc`), token lexemes (`malloc`), and delimiter-matching stack (`malloc`/`realloc`) dynamically with full cleanup (`free`) and no fixed-size buffer overflows.
- **Comment Removal:** Removes single-line (`//`) and multi-line (`/* ... */`) comments in place using read/write pointers while preserving string/character literals, separating adjacent tokens, preserving newlines for accurate line tracking, and flagging unterminated block comments.
- **Whitespace Normalization:** Collapses extra spaces and tabs in place while preserving spaces inside string and character literals and normalizing CRLF/CR newlines.
- **Token Classification & Line Tracking:** Recognizes and tracks 1-based line numbers for:
  - Keywords (C89/C99/C11)
  - Identifiers
  - Integer Constants (decimal, octal, hexadecimal, binary, suffixes)
  - Floating Constants (decimal, leading-dot, scientific notation, suffixes)
  - String Literals (with escape sequences and line continuations)
  - Character Literals (single char, escapes, octal/hex escapes)
  - Operators (single-character and multi-character, longest-match first including `<<=` and `>>=`)
  - Special Symbols (`(`, `)`, `{`, `}`, `[`, `]`, `;`, `,`)
  - Preprocessor Directives (`#include`, `#define`, etc., with `\` continuations)
  - Invalid Constants, Invalid String/Character Literals, and Unknown Tokens
- **Basic Error Reporting:** Reports unmatched/extra/missing delimiters (`()`, `{}`, `[]`), unterminated comments, invalid literals/constants, and missing semicolons (including on the final line without a trailing newline).
- **Summary Output:** Prints a formatted token table followed by token counts by category and total errors.
- **Symbol Table Generation:** Builds a dynamically allocated symbol table of unique identifiers showing inferred kind (`function` when followed by `(`, otherwise `identifier`), first-seen line number, and total occurrence count.

## Project Structure

- `main.c` — CLI argument handling, file loading, preprocessing orchestration, output, and memory cleanup.
- `lexer.h` — Token types, data structures, and function declarations.
- `lexer.c` — Comment removal, whitespace normalization, pointer-based tokenizer, dynamic token list/stack, and diagnostics.
- `Makefile` — Build, run, test, and clean targets using GCC (`-Wall -Wextra -Werror -pedantic -std=c11`).
- `input.c` — Sample file containing valid tokens and intentional errors (invalid float, invalid char, missing semicolon, mismatched delimiter).
- `sample_full.c` — Clean sample file covering comments, preprocessor directives, hex/binary/float/scientific constants, escaped literals, inline comments, and compound operators.

## Build & Run

Using `gcc` directly:

```bash
gcc -Wall -Wextra -Werror -pedantic -std=c11 main.c lexer.c -o lexer
./lexer sample_full.c
./lexer input.c
```

Using `make`:

```bash
make
make test
make run
```

On Windows (PowerShell with MinGW/MSYS2 GCC installed):

```powershell
gcc -Wall -Wextra -Werror -pedantic -std=c11 main.c lexer.c -o lexer.exe
.\lexer.exe sample_full.c
.\lexer.exe input.c
```

Exit code is `0` when no errors are detected and `1` when invalid arguments, file errors, or lexical/syntax errors are found.

## Technologies Used

- **Language:** C (ISO C11)
- **Compiler:** GCC
- **Concepts:** File Handling, Pointers, Dynamic Memory Allocation (`malloc`, `realloc`, `free`), String Processing, Dynamic Stack, Lexical Scanning
