/*
 * libFuzzer target for cJSON (Src/cJSON.c): parse arbitrary bytes, and for
 * every document that parses, check that printing is stable (print, parse,
 * print gives the same text), that a deep copy prints the same, and that
 * comparing, minifying and preallocated printing do not overrun their
 * buffers. (cJSON_Compare looks object members up by key, so a document with
 * a duplicate key does not compare equal to its own copy; that is cJSON's
 * documented behaviour, not checked here.)
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"

static void require(int condition) {
    if (!condition) {
        abort();
    }
}

static void check_document(const cJSON *json) {
    char *printed = cJSON_PrintUnformatted(json);
    require(printed != NULL);
    cJSON *reparsed = cJSON_Parse(printed);
    require(reparsed != NULL);
    char *reprinted = cJSON_PrintUnformatted(reparsed);
    require(reprinted != NULL && strcmp(printed, reprinted) == 0);

    cJSON *copy = cJSON_Duplicate(reparsed, 1);
    require(copy != NULL);
    char *copy_printed = cJSON_PrintUnformatted(copy);
    require(copy_printed != NULL && strcmp(printed, copy_printed) == 0);
    (void)cJSON_Compare(reparsed, copy, 1);
    (void)cJSON_Compare(reparsed, copy, 0);

    char small[64];
    (void)cJSON_PrintPreallocated(reparsed, small, (int)sizeof small, 1);

    char *formatted = cJSON_Print(json);
    require(formatted != NULL);
    cJSON_Minify(formatted);
    require(strcmp(formatted, printed) == 0);

    cJSON_free(formatted);
    cJSON_free(copy_printed);
    cJSON_Delete(copy);
    cJSON_free(reprinted);
    cJSON_Delete(reparsed);
    cJSON_free(printed);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    char *text = malloc(size + 1);
    if (text == NULL) {
        return 0;
    }
    memcpy(text, data, size);
    text[size] = '\0';

    const char *end = NULL;
    cJSON *json = cJSON_ParseWithOpts(text, &end, 0);
    if (json != NULL) {
        require(end >= text && end <= text + size);
        check_document(json);
        cJSON_Delete(json);
    }

    cJSON_Minify(text);
    free(text);
    return 0;
}
