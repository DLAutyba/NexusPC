#include "json.h"

#include <iostream>
#include <stdexcept>

int main() {
    json::Value root = json::Value::MakeObj();
    const std::string expected = "quote: \"; slash: \\; line1\nline2\ttab; UTF-8: Привет 🌍";
    root.Set("message", json::Value::MakeStr(expected));
    root.Set("enabled", json::Value::MakeBool(true));
    json::Value values = json::Value::MakeArr();
    values.Push(json::Value::MakeInt(42));
    values.Push(json::Value::MakeStr("x"));
    root.Set("values", std::move(values));

    const std::string serialized = root.Dump();
    const json::Value parsed = json::Value::Parse(serialized);
    if (parsed.GetString("message") != expected || !parsed.GetBool("enabled")) {
        std::cerr << "JSON round-trip mismatch\n";
        return 1;
    }
    const auto* array = parsed.Find("values");
    if (!array || !array->IsArr() || array->arr.size() != 2 || array->arr[0].AsInt() != 42) {
        std::cerr << "JSON array round-trip mismatch\n";
        return 1;
    }

    bool rejectedDuplicate = false;
    try { (void)json::Value::Parse("{\"a\":1,\"a\":2}"); }
    catch (const std::exception&) { rejectedDuplicate = true; }
    if (!rejectedDuplicate) {
        std::cerr << "Duplicate JSON object key was not rejected\n";
        return 1;
    }

    std::cout << "PASS: JSON escaping, UTF-8 round-trip, arrays, and duplicate-key rejection.\n";
    return 0;
}
