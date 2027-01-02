// cJSON 1.7.8 (Src/cJSON.c): parsing, printing, building, querying and
// editing JSON, including malformed input and allocation failure.
#include <array>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

#include "cJSON.h"
#include "check.h"
#include "limited_alloc.h"

namespace {

/** Owns a cJSON tree. */
struct Json {
    cJSON *item;
    explicit Json(cJSON *it) : item(it) {}
    Json(const Json &) = delete;
    Json &operator=(const Json &) = delete;
    ~Json() { cJSON_Delete(item); }
};

/** Owns a string cJSON printed. */
std::string take(char *text) {
    if (text == nullptr) {
        return "<null>";
    }
    std::string copy(text);
    cJSON_free(text);
    return copy;
}

std::string compact(const char *json) {
    const Json parsed(cJSON_Parse(json));
    return parsed.item == nullptr ? "<invalid>" : take(cJSON_PrintUnformatted(parsed.item));
}

void test_version(Checker &expect) { expect(std::string(cJSON_Version()) == "1.7.8", "version string"); }

void test_parse_values(Checker &expect) {
    expect(compact("null") == "null" && compact("true") == "true" && compact("false") == "false", "literals");
    expect(compact(" [1, -2.5, 3e2, 0.125, 2E-1] ") == "[1,-2.5,300,0.125,0.2]", "numbers");
    expect(compact("1e400") == "null", "an infinite number prints as null");
    expect(compact(R"("a\"b\\c\/d\b\f\n\r\t")") == R"("a\"b\\c/d\b\f\n\r\t")", "string escapes");
    expect(compact(R"("\u0041\u00e9\u20ac\ud83d\ude00")") ==
               "\"A\x{c3}\x{a9}\x{e2}\x{82}\x{ac}\x{f0}\x{9f}\x{98}\x{80}\"",
           "\\u escapes to UTF-8, surrogate pairs included");
    expect(compact("\"\x{01}\"") == R"("\u0001")", "control characters print as \\u escapes");
    expect(compact(R"({"a":{"b":[{},[]]},"c":"d"})") == R"({"a":{"b":[{},[]]},"c":"d"})", "nesting");
    expect(compact("\x{ef}\x{bb}\x{bf}{}") == "{}", "a UTF-8 byte order mark is skipped");
}

void test_parse_errors(Checker &expect) {
    const auto bad = std::to_array<const char *>(
        {"",      "nul",     "[1,",       "[1 2]",       "{\"a\" 1}",         "{\"a\":}",        "{1:2}",
         "\"abc", R"("\x")", R"("\u12")", R"("\ud800")", R"("\ud800\u0041")", R"("\udc00")",     "{\"a\":1,}",
         "-",     "[",       "{",         "tru",         "[\"a\":1]",         R"({"a":1 "b":2})"});
    bool all_rejected = true;
    for (const char *text : bad) {
        const Json parsed(cJSON_Parse(text));
        all_rejected = all_rejected && parsed.item == nullptr;
    }
    expect(all_rejected, "malformed JSON is rejected");
    const Json none(cJSON_Parse(nullptr));
    expect(none.item == nullptr, "no input, no tree");

    const char *text = "[1, 2 x";
    const Json broken(cJSON_Parse(text));
    expect(broken.item == nullptr && cJSON_GetErrorPtr() != nullptr && *cJSON_GetErrorPtr() == 'x',
           "the error pointer shows where parsing stopped");

    std::string deep;
    for (int i = 0; i <= CJSON_NESTING_LIMIT; i++) {
        deep += '[';
    }
    const Json too_deep(cJSON_Parse(deep.c_str()));
    expect(too_deep.item == nullptr, "nesting beyond the limit is rejected");
}

void test_parse_with_opts(Checker &expect) {
    const char *end = nullptr;
    const char *text = "{\"a\":1} trailing";
    const Json lax(cJSON_ParseWithOpts(text, &end, 0));
    expect(lax.item != nullptr && end != nullptr && std::strcmp(end, " trailing") == 0,
           "without null termination required, parsing stops after the value");
    const Json strict(cJSON_ParseWithOpts(text, &end, 1));
    expect(strict.item == nullptr, "with it required, trailing text is an error");
    const Json strict_ok(cJSON_ParseWithOpts("[1]  ", &end, 1));
    expect(strict_ok.item != nullptr && *end == '\0', "trailing white space is fine");
    const Json failed(cJSON_ParseWithOpts("[", &end, 0));
    expect(failed.item == nullptr && end != nullptr, "on error the end pointer marks the error");
}

void test_print(Checker &expect) {
    const Json tree(cJSON_Parse(R"({"name":"x","list":[1,2],"empty":{},"none":[]})"));
    expect(take(cJSON_Print(tree.item)) ==
               "{\n\t\"name\":\t\"x\",\n\t\"list\":\t[1, 2],\n\t\"empty\":\t{\n\t},\n\t\"none\":\t[]\n}",
           "formatted printing");
    expect(take(cJSON_PrintBuffered(tree.item, 1, 0)) == R"({"name":"x","list":[1,2],"empty":{},"none":[]})",
           "buffered printing grows its buffer");
    expect(take(cJSON_PrintBuffered(tree.item, 0, 1)).contains("\"list\":\t[1, 2]"), "buffered formatted printing");
    expect(take(cJSON_PrintBuffered(tree.item, -1, 0)) == "<null>", "a negative buffer size is refused");

    std::array<char, 128> buffer{};
    expect(cJSON_PrintPreallocated(tree.item, buffer.data(), static_cast<int>(buffer.size()), 0) == 1 &&
               std::string(buffer.data()) == R"({"name":"x","list":[1,2],"empty":{},"none":[]})",
           "printing into a caller's buffer");
    expect(cJSON_PrintPreallocated(tree.item, buffer.data(), 8, 0) == 0, "a buffer too small fails");
    expect(cJSON_PrintPreallocated(tree.item, nullptr, 8, 0) == 0, "no buffer fails");
    expect(take(cJSON_Print(nullptr)) == "<null>", "printing nothing gives nothing");

    const Json raw(cJSON_CreateRaw(R"({"pre":"made"})"));
    expect(take(cJSON_PrintUnformatted(raw.item)) == R"({"pre":"made"})", "raw JSON prints as is");
    const Json numbers(cJSON_Parse("[0.1, 123456789012, 1.5e-10, -1e20]"));
    expect(take(cJSON_PrintUnformatted(numbers.item)) == "[0.1,123456789012,1.5e-10,-1e+20]",
           "numbers print with as many digits as needed");
}

void test_build(Checker &expect) {
    const Json root(cJSON_CreateObject());
    cJSON_AddNullToObject(root.item, "null");
    cJSON_AddTrueToObject(root.item, "yes");
    cJSON_AddFalseToObject(root.item, "no");
    cJSON_AddBoolToObject(root.item, "bool", 1);
    cJSON_AddNumberToObject(root.item, "n", 42);
    cJSON_AddStringToObject(root.item, "s", "text");
    cJSON_AddRawToObject(root.item, "raw", "[1]");
    cJSON *inner = cJSON_AddObjectToObject(root.item, "obj");
    cJSON *list = cJSON_AddArrayToObject(root.item, "arr");
    cJSON_AddItemToArray(list, cJSON_CreateBool(0));
    cJSON_AddItemToArray(list, cJSON_CreateNull());
    cJSON_AddItemToObjectCS(inner, "const", cJSON_CreateTrue());
    cJSON_AddItemToObject(inner, "f", cJSON_CreateFalse());
    expect(take(cJSON_PrintUnformatted(root.item)) ==
               R"({"null":null,"yes":true,"no":false,"bool":true,"n":42,"s":"text","raw":[1],)"
               R"("obj":{"const":true,"f":false},"arr":[false,null]})",
           "every kind of value can be added");
    expect(cJSON_AddNumberToObject(nullptr, "x", 1) == nullptr, "adding to nothing fails");

    const std::array ints{1, 2, 3};
    const std::array floats{0.5F, 1.5F};
    const std::array doubles{0.25, -2.0};
    std::array<const char *, 2> strings{"a", "b"};
    const Json arrays(cJSON_CreateArray());
    cJSON_AddItemToArray(arrays.item, cJSON_CreateIntArray(ints.data(), static_cast<int>(ints.size())));
    cJSON_AddItemToArray(arrays.item, cJSON_CreateFloatArray(floats.data(), static_cast<int>(floats.size())));
    cJSON_AddItemToArray(arrays.item, cJSON_CreateDoubleArray(doubles.data(), static_cast<int>(doubles.size())));
    cJSON_AddItemToArray(arrays.item, cJSON_CreateStringArray(strings.data(), static_cast<int>(strings.size())));
    expect(take(cJSON_PrintUnformatted(arrays.item)) == R"([[1,2,3],[0.5,1.5],[0.25,-2],["a","b"]])",
           "arrays from C arrays");
    expect(cJSON_CreateIntArray(nullptr, 2) == nullptr && cJSON_CreateStringArray(strings.data(), -1) == nullptr,
           "invalid C arrays are refused");

    cJSON *number = cJSON_CreateNumber(1.0);
    cJSON_SetNumberHelper(number, 7.9);
    expect(number->valueint == 7 && number->valuedouble == 7.9, "setting a number updates both values");
    cJSON_SetNumberHelper(number, 1e20);
    expect(number->valueint == INT_MAX, "valueint saturates");
    cJSON_SetNumberHelper(number, -1e20);
    expect(number->valueint == INT_MIN, "in both directions");
    cJSON_Delete(number);
}

void test_references(Checker &expect) {
    static const char shared[] = "shared";
    const Json root(cJSON_CreateObject());
    const Json child(cJSON_CreateArray());
    cJSON_AddItemToArray(child.item, cJSON_CreateNumber(5));
    cJSON_AddItemReferenceToObject(root.item, "ref", child.item);
    cJSON_AddItemToObject(root.item, "str", cJSON_CreateStringReference(shared));
    cJSON_AddItemToObject(root.item, "objref", cJSON_CreateObjectReference(child.item));
    cJSON_AddItemToObject(root.item, "arrref", cJSON_CreateArrayReference(child.item));
    const Json list(cJSON_CreateArray());
    cJSON_AddItemReferenceToArray(list.item, child.item);
    expect(take(cJSON_PrintUnformatted(list.item)) == "[[5]]", "a reference in an array prints its target");
    expect(cJSON_GetStringValue(cJSON_GetObjectItem(root.item, "str")) == std::string("shared"),
           "a string reference shares the caller's text");
    // Deleting root and list must not free child or the shared text.
}

void test_query(Checker &expect) {
    const Json tree(cJSON_Parse(R"({"Key":[10,20,30],"text":"hi","num":1.5})"));
    const cJSON *array = cJSON_GetObjectItemCaseSensitive(tree.item, "Key");
    expect(cJSON_GetArraySize(array) == 3 && cJSON_GetArrayItem(array, 2)->valueint == 30, "array size and items");
    expect(cJSON_GetArrayItem(array, 3) == nullptr && cJSON_GetArrayItem(array, -1) == nullptr, "out of range");
    expect(cJSON_GetObjectItem(tree.item, "key") == array, "object lookup ignores case");
    expect(cJSON_GetObjectItemCaseSensitive(tree.item, "key") == nullptr, "unless asked not to");
    expect(cJSON_HasObjectItem(tree.item, "text") && !cJSON_HasObjectItem(tree.item, "missing"), "HasObjectItem");
    expect(cJSON_GetStringValue(cJSON_GetObjectItem(tree.item, "text")) == std::string("hi"), "string value");
    expect(cJSON_GetStringValue(cJSON_GetObjectItem(tree.item, "num")) == nullptr, "a number has no string value");
    const cJSON *num = cJSON_GetObjectItem(tree.item, "num");
    expect(cJSON_IsNumber(num) && !cJSON_IsString(num) && !cJSON_IsArray(num) && !cJSON_IsObject(num) &&
               !cJSON_IsBool(num) && !cJSON_IsNull(num) && !cJSON_IsRaw(num) && !cJSON_IsInvalid(num) &&
               !cJSON_IsTrue(num) && !cJSON_IsFalse(num),
           "type predicates");
    expect(!cJSON_IsNumber(nullptr) && !cJSON_IsInvalid(nullptr), "predicates on nothing are false");
    expect(cJSON_GetArraySize(nullptr) == 0 && cJSON_GetObjectItem(nullptr, "a") == nullptr, "queries on nothing");
}

void test_edit(Checker &expect) {
    const Json tree(cJSON_Parse(R"({"a":1,"b":2,"c":3,"list":[1,2,3]})"));
    cJSON *list = cJSON_GetObjectItem(tree.item, "list");
    cJSON_InsertItemInArray(list, 0, cJSON_CreateNumber(0));
    cJSON_InsertItemInArray(list, 10, cJSON_CreateNumber(4));
    expect(compact(take(cJSON_PrintUnformatted(list)).c_str()) == "[0,1,2,3,4]",
           "insert at the front and past the end");
    cJSON_ReplaceItemInArray(list, 1, cJSON_CreateString("one"));
    cJSON_DeleteItemFromArray(list, 0);
    cJSON *detached = cJSON_DetachItemFromArray(list, 3);
    expect(detached != nullptr && detached->valueint == 4, "detach from an array");
    cJSON_Delete(detached);
    expect(take(cJSON_PrintUnformatted(list)) == "[\"one\",2,3]", "replace, delete and detach in arrays");

    cJSON_ReplaceItemInObject(tree.item, "a", cJSON_CreateString("A"));
    cJSON_ReplaceItemInObjectCaseSensitive(tree.item, "b", cJSON_CreateString("B"));
    cJSON_DeleteItemFromObject(tree.item, "C");
    cJSON_DeleteItemFromObjectCaseSensitive(tree.item, "list");
    expect(take(cJSON_PrintUnformatted(tree.item)) == R"({"a":"A","b":"B"})", "replace and delete in objects");
    cJSON *b = cJSON_DetachItemFromObjectCaseSensitive(tree.item, "b");
    cJSON *a = cJSON_DetachItemFromObject(tree.item, "A");
    expect(a != nullptr && b != nullptr && cJSON_GetArraySize(tree.item) == 0, "detach from an object");
    cJSON_Delete(a);
    cJSON_Delete(b);
    expect(cJSON_DetachItemViaPointer(tree.item, nullptr) == nullptr, "detaching nothing gives nothing");
    expect(!cJSON_ReplaceItemViaPointer(tree.item, nullptr, nullptr), "replacing nothing fails");
}

void test_duplicate_and_compare(Checker &expect) {
    const char *text = R"({"a":[1,2,{"b":null}],"c":"d","e":true,"f":1.5,"g":{}})";
    const Json original(cJSON_Parse(text));
    const Json deep(cJSON_Duplicate(original.item, 1));
    const Json shallow(cJSON_Duplicate(original.item, 0));
    expect(cJSON_Compare(original.item, deep.item, 1), "a deep copy compares equal");
    expect(cJSON_GetArraySize(shallow.item) == 0, "a shallow copy of an object has no members");
    expect(cJSON_Duplicate(nullptr, 1) == nullptr, "copying nothing gives nothing");

    const Json other(cJSON_Parse(R"({"A":[1,2,{"B":null}],"C":"d","E":true,"F":1.5,"G":{}})"));
    expect(cJSON_Compare(original.item, other.item, 0) && !cJSON_Compare(original.item, other.item, 1),
           "key case matters only when asked");
    const Json changed(cJSON_Parse(R"({"a":[1,2,{"b":null}],"c":"x","e":true,"f":1.5,"g":{}})"));
    expect(!cJSON_Compare(original.item, changed.item, 1), "a changed value compares unequal");
    const Json fewer(cJSON_Parse("{\"a\":[1,2]}"));
    expect(!cJSON_Compare(original.item, fewer.item, 1), "a missing member compares unequal");
    const Json number_a(cJSON_Parse("1"));
    const Json number_b(cJSON_Parse("2"));
    const Json text_a(cJSON_Parse("\"1\""));
    expect(!cJSON_Compare(number_a.item, number_b.item, 1) && !cJSON_Compare(number_a.item, text_a.item, 1),
           "different numbers, or different types, are unequal");
    expect(!cJSON_Compare(nullptr, number_a.item, 1), "nothing equals nothing only");
    const Json raw_a(cJSON_CreateRaw("[1]"));
    const Json raw_b(cJSON_CreateRaw("[1]"));
    expect(cJSON_Compare(raw_a.item, raw_b.item, 1), "raw values compare by text");
}

void test_minify(Checker &expect) {
    // cJSON_Minify works in place and ends the shorter text with a NUL.
    std::string text = "{ \"a\" : [ 1, 2 ], // comment\n \"b\" : \"x y\" /* block */ }\r\n";
    cJSON_Minify(text.data());
    expect(std::string(text.c_str()) == R"({"a":[1,2],"b":"x y"})", "minify drops white space and comments");
    std::string escaped = R"(["a\" b"])";
    cJSON_Minify(escaped.data());
    expect(std::string(escaped.c_str()) == R"(["a\" b"])", "but keeps escaped quotes inside strings");
}

// ---- allocation failure (the allocator is limited_alloc.c) ----
void test_allocation_failure(Checker &expect) {
    cJSON_Hooks hooks{&limited_malloc, &limited_free};
    cJSON_InitHooks(&hooks);
    const char *text = R"({"a":[1,"two",{"three":3}],"b":"text"})";
    bool all_handled = true;
    for (int budget = 0; budget < 12; budget++) {
        limited_alloc_set_budget(budget);
        cJSON *tree = cJSON_Parse(text);
        limited_alloc_set_budget(budget);
        char *printed = tree == nullptr ? nullptr : cJSON_PrintBuffered(tree, 1, 0);
        limited_alloc_set_budget(budget);
        cJSON *copy = tree == nullptr ? nullptr : cJSON_Duplicate(tree, 1);
        limited_alloc_set_budget(-1);
        all_handled = all_handled && (tree == nullptr || budget > 0);
        cJSON_free(printed);
        cJSON_Delete(copy);
        cJSON_Delete(tree);
    }
    limited_alloc_set_budget(-1);
    expect(all_handled, "running out of memory at any point fails cleanly");
    cJSON_InitHooks(nullptr);
    const Json after(cJSON_Parse("[1]"));
    expect(after.item != nullptr, "the default allocator is back");
}

} // namespace

int main() {
    Checker expect;
    test_version(expect);
    test_parse_values(expect);
    test_parse_errors(expect);
    test_parse_with_opts(expect);
    test_print(expect);
    test_build(expect);
    test_references(expect);
    test_query(expect);
    test_edit(expect);
    test_duplicate_and_compare(expect);
    test_minify(expect);
    test_allocation_failure(expect);
    if (expect.failures() != 0) {
        std::cerr << expect.failures() << " expectation(s) failed\n";
        return EXIT_FAILURE;
    }
    std::cout << "all cJSON tests passed\n";
    return EXIT_SUCCESS;
}
