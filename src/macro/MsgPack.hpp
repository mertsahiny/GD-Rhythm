#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace gdrhythm::msgpack {

struct Value {
    enum class Type { Nil, Boolean, Signed, Unsigned, Number, String, Array, Map };
    Type type = Type::Nil;
    bool boolean = false;
    std::int64_t signedValue = 0;
    std::uint64_t unsignedValue = 0;
    double number = 0.0;
    std::string string;
    std::vector<Value> array;
    std::vector<std::pair<std::string, Value>> map;

    Value const* get(std::string const& key) const {
        for (auto const& entry : map) if (entry.first == key) return &entry.second;
        return nullptr;
    }
    std::uint64_t asUnsigned(std::uint64_t fallback = 0) const {
        if (type == Type::Unsigned) return unsignedValue;
        if (type == Type::Signed && signedValue >= 0) return static_cast<std::uint64_t>(signedValue);
        if (type == Type::Number && number >= 0) return static_cast<std::uint64_t>(number);
        return fallback;
    }
    double asNumber(double fallback = 0.0) const {
        if (type == Type::Number) return number;
        if (type == Type::Unsigned) return static_cast<double>(unsignedValue);
        if (type == Type::Signed) return static_cast<double>(signedValue);
        return fallback;
    }
    bool asBool(bool fallback = false) const {
        return type == Type::Boolean ? boolean : fallback;
    }
};

class Reader {
public:
    explicit Reader(std::vector<std::uint8_t> const& bytes) : m_bytes(bytes) {}

    bool parse(Value& out) {
        return read(out, 0) && m_pos == m_bytes.size();
    }

private:
    bool byte(std::uint8_t& out) {
        if (m_pos >= m_bytes.size()) return false;
        out = m_bytes[m_pos++];
        return true;
    }
    bool be(std::size_t count, std::uint64_t& out) {
        if (count > 8 || count > m_bytes.size() - m_pos) return false;
        out = 0;
        for (std::size_t i = 0; i < count; ++i) out = (out << 8) | m_bytes[m_pos++];
        return true;
    }
    bool string(std::size_t count, std::string& out) {
        if (count > m_bytes.size() - m_pos) return false;
        out.assign(reinterpret_cast<char const*>(m_bytes.data() + m_pos), count);
        m_pos += count;
        return true;
    }
    bool skip(std::size_t count) {
        if (count > m_bytes.size() - m_pos) return false;
        m_pos += count;
        return true;
    }
    bool read(Value& v, unsigned depth) {
        if (depth > 64) return false;
        std::uint8_t t;
        if (!byte(t)) return false;
        if (t <= 0x7f) { v.type=Value::Type::Unsigned; v.unsignedValue=t; return true; }
        if (t >= 0xe0) { v.type=Value::Type::Signed; v.signedValue=static_cast<std::int8_t>(t); return true; }
        if ((t & 0xe0) == 0xa0) { v.type=Value::Type::String; return string(t & 0x1f, v.string); }
        if ((t & 0xf0) == 0x90) return array(v, t & 0x0f, depth);
        if ((t & 0xf0) == 0x80) return map(v, t & 0x0f, depth);
        std::uint64_t n=0;
        switch (t) {
            case 0xc0: v.type=Value::Type::Nil; return true;
            case 0xc2: case 0xc3: v.type=Value::Type::Boolean; v.boolean=t==0xc3; return true;
            case 0xcc: if(!be(1,n)) return false; v.type=Value::Type::Unsigned; v.unsignedValue=n; return true;
            case 0xcd: if(!be(2,n)) return false; v.type=Value::Type::Unsigned; v.unsignedValue=n; return true;
            case 0xce: if(!be(4,n)) return false; v.type=Value::Type::Unsigned; v.unsignedValue=n; return true;
            case 0xcf: if(!be(8,n)) return false; v.type=Value::Type::Unsigned; v.unsignedValue=n; return true;
            case 0xd0: if(!be(1,n)) return false; v.type=Value::Type::Signed; v.signedValue=static_cast<std::int8_t>(n); return true;
            case 0xd1: if(!be(2,n)) return false; v.type=Value::Type::Signed; v.signedValue=static_cast<std::int16_t>(n); return true;
            case 0xd2: if(!be(4,n)) return false; v.type=Value::Type::Signed; v.signedValue=static_cast<std::int32_t>(n); return true;
            case 0xd3: if(!be(8,n)) return false; v.type=Value::Type::Signed; v.signedValue=static_cast<std::int64_t>(n); return true;
            case 0xca: { if(!be(4,n)) return false; std::uint32_t bits=static_cast<std::uint32_t>(n); float f; std::memcpy(&f,&bits,4); v.type=Value::Type::Number; v.number=f; return true; }
            case 0xcb: { if(!be(8,n)) return false; double d; std::memcpy(&d,&n,8); v.type=Value::Type::Number; v.number=d; return true; }
            case 0xc4: if(!be(1,n)) return false; v.type=Value::Type::String; return string(n,v.string);
            case 0xc5: if(!be(2,n)) return false; v.type=Value::Type::String; return string(n,v.string);
            case 0xc6: if(!be(4,n)) return false; v.type=Value::Type::String; return string(n,v.string);
            case 0xc7: if(!be(1,n) || !skip(1+n)) return false; v.type=Value::Type::Nil; return true;
            case 0xc8: if(!be(2,n) || !skip(1+n)) return false; v.type=Value::Type::Nil; return true;
            case 0xc9: if(!be(4,n) || !skip(1+n)) return false; v.type=Value::Type::Nil; return true;
            case 0xd4: if(!skip(2)) return false; v.type=Value::Type::Nil; return true;
            case 0xd5: if(!skip(3)) return false; v.type=Value::Type::Nil; return true;
            case 0xd6: if(!skip(5)) return false; v.type=Value::Type::Nil; return true;
            case 0xd7: if(!skip(9)) return false; v.type=Value::Type::Nil; return true;
            case 0xd8: if(!skip(17)) return false; v.type=Value::Type::Nil; return true;
            case 0xd9: if(!be(1,n)) return false; v.type=Value::Type::String; return string(n,v.string);
            case 0xda: if(!be(2,n)) return false; v.type=Value::Type::String; return string(n,v.string);
            case 0xdb: if(!be(4,n)) return false; v.type=Value::Type::String; return string(n,v.string);
            case 0xdc: if(!be(2,n)) return false; return array(v,n,depth);
            case 0xdd: if(!be(4,n)) return false; return array(v,n,depth);
            case 0xde: if(!be(2,n)) return false; return map(v,n,depth);
            case 0xdf: if(!be(4,n)) return false; return map(v,n,depth);
            default: return false;
        }
    }
    bool array(Value& v, std::uint64_t count, unsigned depth) {
        if (count > 5'000'000) return false;
        v.type=Value::Type::Array; v.array.resize(static_cast<std::size_t>(count));
        for (auto& item : v.array) if(!read(item,depth+1)) return false;
        return true;
    }
    bool map(Value& v, std::uint64_t count, unsigned depth) {
        if (count > 1'000'000) return false;
        v.type=Value::Type::Map; v.map.reserve(static_cast<std::size_t>(count));
        for (std::uint64_t i=0;i<count;++i) {
            Value key, value;
            if(!read(key,depth+1) || key.type!=Value::Type::String || !read(value,depth+1)) return false;
            v.map.emplace_back(std::move(key.string),std::move(value));
        }
        return true;
    }

    std::vector<std::uint8_t> const& m_bytes;
    std::size_t m_pos=0;
};

} // namespace gdrhythm::msgpack
