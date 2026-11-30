// Nexus PC Control - JSON parser/serializer implementation
#include "json.h"
#include <stdexcept>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace json {

namespace {

class Parser {
public:
    Parser(const std::string& text) : s_(text) {}

    Value Parse() {
        SkipWs();
        Value v = ParseValue();
        SkipWs();
        if (pos_ != s_.size())
            Fail("trailing data after JSON value");
        return v;
    }

private:
    const std::string& s_;
    size_t pos_ = 0;

    [[noreturn]] void Fail(const char* what) {
        throw std::runtime_error(std::string("JSON error: ") + what +
                                 " at offset " + std::to_string(pos_));
    }

    void SkipWs() {
        while (pos_ < s_.size()) {
            char c = s_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') pos_++;
            else break;
        }
    }

    char Peek() {
        if (pos_ >= s_.size()) Fail("unexpected end of input");
        return s_[pos_];
    }

    char Next() {
        char c = Peek();
        pos_++;
        return c;
    }

    bool Consume(char c) {
        if (pos_ < s_.size() && s_[pos_] == c) { pos_++; return true; }
        return false;
    }

    void Expect(char c) {
        if (!Consume(c)) Fail(std::string("expected '").append(1, c).append("'").c_str());
    }

    Value ParseValue() {
        SkipWs();
        char c = Peek();
        switch (c) {
            case '{': return ParseObject();
            case '[': return ParseArray();
            case '"': { Value v = Value::MakeStr(ParseString()); return v; }
            case 't': ExpectWord("true");  { Value v; v.type = Value::Type::Bool; v.b = true;  return v; }
            case 'f': ExpectWord("false"); { Value v; v.type = Value::Type::Bool; v.b = false; return v; }
            case 'n': ExpectWord("null");  return Value();
            default:  return ParseNumber();
        }
    }

    void ExpectWord(const char* w) {
        size_t len = strlen(w);
        if (pos_ + len > s_.size() || s_.compare(pos_, len, w) != 0)
            Fail("invalid literal");
        pos_ += len;
    }

    Value ParseObject() {
        Value v = Value::MakeObj();
        Expect('{');
        SkipWs();
        if (Consume('}')) return v;
        while (true) {
            SkipWs();
            if (Peek() != '"') Fail("expected object key");
            std::string key = ParseString();
            if (v.Find(key)) Fail("duplicate object key");
            SkipWs();
            Expect(':');
            Value val = ParseValue();
            v.obj.emplace_back(std::move(key), std::move(val));
            SkipWs();
            if (Consume(',')) continue;
            Expect('}');
            break;
        }
        return v;
    }

    Value ParseArray() {
        Value v = Value::MakeArr();
        Expect('[');
        SkipWs();
        if (Consume(']')) return v;
        while (true) {
            Value val = ParseValue();
            v.arr.push_back(std::move(val));
            SkipWs();
            if (Consume(',')) continue;
            Expect(']');
            break;
        }
        return v;
    }

    std::string ParseString() {
        Expect('"');
        std::string out;
        out.reserve(32);
        while (true) {
            if (pos_ >= s_.size()) Fail("unterminated string");
            unsigned char c = static_cast<unsigned char>(s_[pos_++]);
            if (c == '"') break;
            if (c < 0x20) Fail("unescaped control character in string");
            if (c == '\\') {
                if (pos_ >= s_.size()) Fail("unterminated escape");
                char e = s_[pos_++];
                switch (e) {
                    case '"':  out += '"';  break;
                    case '\\': out += '\\'; break;
                    case '/':  out += '/';  break;
                    case 'b':  out += '\b'; break;
                    case 'f':  out += '\f'; break;
                    case 'n':  out += '\n'; break;
                    case 'r':  out += '\r'; break;
                    case 't':  out += '\t'; break;
                    case 'u': {
                        unsigned cp = ParseHex4();
                        if (cp >= 0xD800 && cp <= 0xDBFF) {
                            // A high surrogate must be followed by one low surrogate.
                            if (pos_ + 1 >= s_.size() || s_[pos_] != '\\' || s_[pos_ + 1] != 'u')
                                Fail("unpaired high surrogate");
                            pos_ += 2;
                            const unsigned lo = ParseHex4();
                            if (lo < 0xDC00 || lo > 0xDFFF) Fail("invalid low surrogate");
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                            Fail("unpaired low surrogate");
                        }
                        AppendUtf8(out, cp);
                        break;
                    }
                    default: Fail("invalid escape");
                }
            } else {
                out += c;
            }
        }
        return out;
    }

    unsigned ParseHex4() {
        if (pos_ + 4 > s_.size()) Fail("bad \\u escape");
        unsigned v = 0;
        for (int i = 0; i < 4; i++) {
            char c = s_[pos_++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= (c - '0');
            else if (c >= 'a' && c <= 'f') v |= (c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= (c - 'A' + 10);
            else Fail("bad hex digit");
        }
        return v;
    }

    static void AppendUtf8(std::string& out, unsigned cp) {
        if (cp < 0x80) {
            out += (char)cp;
        } else if (cp < 0x800) {
            out += (char)(0xC0 | (cp >> 6));
            out += (char)(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += (char)(0xE0 | (cp >> 12));
            out += (char)(0x80 | ((cp >> 6) & 0x3F));
            out += (char)(0x80 | (cp & 0x3F));
        } else {
            out += (char)(0xF0 | (cp >> 18));
            out += (char)(0x80 | ((cp >> 12) & 0x3F));
            out += (char)(0x80 | ((cp >> 6) & 0x3F));
            out += (char)(0x80 | (cp & 0x3F));
        }
    }

    Value ParseNumber() {
        size_t start = pos_;
        if (Consume('-')) {}
        if (pos_ >= s_.size()) Fail("bad number");
        if (Peek() == '0') {
            pos_++;
        } else if (Peek() >= '1' && Peek() <= '9') {
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') pos_++;
        } else {
            Fail("bad number");
        }
        if (Consume('.')) {
            if (pos_ >= s_.size() || s_[pos_] < '0' || s_[pos_] > '9') Fail("bad fraction");
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') pos_++;
        }
        if (Consume('e') || Consume('E')) {
            Consume('+') || Consume('-');
            if (pos_ >= s_.size() || s_[pos_] < '0' || s_[pos_] > '9') Fail("bad exponent");
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') pos_++;
        }
        std::string numStr = s_.substr(start, pos_ - start);
        Value v;
        v.type = Value::Type::Num;
        v.num = strtod(numStr.c_str(), nullptr);
        if (std::isnan(v.num) || std::isinf(v.num)) Fail("bad number value");
        return v;
    }
};

std::string JsonEscapeLocal(const std::string& s) {
    static constexpr char hex[] = "0123456789abcdef";
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    out += "\\u00";
                    out += hex[c >> 4];
                    out += hex[c & 0x0f];
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out;
}

void DumpStr(const std::string& s, std::string& out) {
    out += '"';
    out += JsonEscapeLocal(s);
    out += '"';
}

void DumpValue(const Value& v, std::string& out) {
    switch (v.type) {
        case Value::Type::Null:  out += "null"; break;
        case Value::Type::Bool:  out += v.b ? "true" : "false"; break;
        case Value::Type::Num: {
            double n = v.num;
            if (n == (double)(long long)n && fabs(n) < 9.2e18) {
                char buf[32];
                snprintf(buf, sizeof(buf), "%lld", (long long)n);
                out += buf;
            } else {
                char buf[32];
                snprintf(buf, sizeof(buf), "%.6g", n);
                out += buf;
            }
            break;
        }
        case Value::Type::Str:  DumpStr(v.str, out); break;
        case Value::Type::Arr: {
            out += '[';
            bool first = true;
            for (auto& e : v.arr) {
                if (!first) out += ',';
                first = false;
                DumpValue(e, out);
            }
            out += ']';
            break;
        }
        case Value::Type::Obj: {
            out += '{';
            bool first = true;
            for (auto& kv : v.obj) {
                if (!first) out += ',';
                first = false;
                DumpStr(kv.first, out);
                out += ':';
                DumpValue(kv.second, out);
            }
            out += '}';
            break;
        }
    }
}

} // namespace

Value Value::Parse(const std::string& text) {
    Parser p(text);
    return p.Parse();
}

std::string Value::Dump() const {
    std::string out;
    out.reserve(256);
    DumpValue(*this, out);
    return out;
}

} // namespace json
