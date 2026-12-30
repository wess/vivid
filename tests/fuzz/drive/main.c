/* For compilers without libFuzzer. The arguments are the number of rounds and the seed. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint32_t seed;

static uint32_t roll(uint32_t n) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed % n;
}

static const char *const words[] = {
    "# ", "## ", "- ", "- [ ] ", "- [x] ", "* ", "1. ", "> ", "```", "```c\n", "~~~", "`", "``", "**", "*", "_", "__", "~~", "[", "](", ")",
    "![", "<", ">", "|", "|---|", "---\n", "\\", "&amp;", "https://a.b/c", "\n", "\n\n", "\r\n", "\t", "    ", " ", "word", "\"", "'", "/*", "*/",
    "//", "#", "{", "}", "(", ";", ":", "=", "0x1f", "1.5e3", "true", "if", "def ", "\xc3\xa9", "\xf0\x9f\x98\x80", "\xd7\xa9", "\xff", "\xe2\x80",
};

int main(int count, char **arguments) {
    enum { MOST = 2048 };
    const unsigned long rounds = count > 1 ? strtoul(arguments[1], NULL, 10) : 2000;
    seed = count > 2 ? (uint32_t)strtoul(arguments[2], NULL, 10) | 1 : 0x2545f491;
    for (unsigned long i = 0; i < rounds; ++i) {
        const size_t limit = 1 + roll(i % 50 ? 200 : MOST);
        uint8_t *text = malloc(limit);
        if (!text) return 1;
        size_t size = 0;
        text[size++] = (uint8_t)roll(256);
        while (size < limit) {
            const char *word = words[roll(sizeof(words) / sizeof(*words))];
            const size_t bytes = strlen(word);
            if (roll(12) == 0 || bytes > limit - size) text[size++] = (uint8_t)roll(256);
            else { memcpy(text + size, word, bytes); size += bytes; }
        }
        LLVMFuzzerTestOneInput(text, size);
        free(text);
    }
    printf("%lu documents\n", rounds);
    return 0;
}
