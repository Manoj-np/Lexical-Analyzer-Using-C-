#include <stdio.h>
#define MAX_COUNT 100

/*
 * Multi-line comment sample:
 * Line numbers after this block should remain accurate.
 */
int main(void) {
    // Single-line comment
    int count = 42;
    int hex = 0x1A;
    int bin = 0b1010;
    unsigned long big = 1000UL;
    float pi = 3.14159f;
    double sci = 1.5e-3;
    char ch = 'Z';
    char esc = '\n';
    char sp = ' ';
    const char *msg = "Hello   world // not a comment /* still text */";

    int/*inline comment*/value = count + hex;
    value <<= 1;

    if (value >= MAX_COUNT && pi != 0.0f) {
        printf("%s %c %c %d %.2f %.4f %d %lu\n",
               msg, ch, esc, bin, pi, sci, value, big);
    }

    (void)sp;
    return 0;
}
