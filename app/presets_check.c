//go:build ignore

// For presets_test.go: what the firmware's own code says about each text it's given.
#include <stdio.h>
#include <stdlib.h>

#include "presets.h"

int main(int n_args, char **args) {
    FILE *in = n_args > 1 ? fopen(args[1], "rb") : NULL;   // not stdin: Windows would change it
    if (!in) return 1;
    static presets_t p;
    unsigned char head[4];
    while (fread(head, 1, 4, in) == 4) {
        size_t n = head[0] | head[1] << 8;
        char *text = malloc(n + 1);
        if (fread(text, 1, n, in) != n) return 1;
        const char *why;
        int line = presets_parse(&p, text, n, &why);
        printf("%d %s\n", line, line ? why : "");
        free(text);
    }
    return 0;
}
