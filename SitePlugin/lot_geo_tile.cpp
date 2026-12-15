// 3dEngine_web src/lot_geo_tile.cpp 를 옮겨 온 것(WebGPU_CMake 286c527 — 종류 4 격자 포함) — toLocal/fromLocal(lot_shp 필요)만 뺌. 고치지 말고 원본을 다시 옮길 것
// 지도 자료 타일 (LGT1) - lot_geo_tile.h, docs/geo_tiles.md
#include "lot_geo_tile.h"


#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace lot_geo {

namespace {

constexpr double kUnit = 1e7;            // 1e-7° 정수
constexpr uint8_t kVersion = 1;
constexpr double kMetersPerDeg = 111320.0;   // spill 대략용

void putVarint(std::vector<uint8_t>& o, uint64_t v) {
    while (v >= 0x80) { o.push_back(static_cast<uint8_t>(v | 0x80)); v >>= 7; }
    o.push_back(static_cast<uint8_t>(v));
}
void putZigzag(std::vector<uint8_t>& o, int64_t v) { putVarint(o, (static_cast<uint64_t>(v) << 1) ^ static_cast<uint64_t>(v >> 63)); }
void putBytes(std::vector<uint8_t>& o, const std::string& s) { putVarint(o, s.size()); o.insert(o.end(), s.begin(), s.end()); }
void putI32(std::vector<uint8_t>& o, int32_t v) { for (int i = 0; i < 4; ++i) o.push_back(static_cast<uint8_t>(static_cast<uint32_t>(v) >> (8 * i))); }

struct Reader {
    const uint8_t* p;
    const uint8_t* end;
    bool bad = false;
    uint64_t varint() {
        uint64_t v = 0;
        for (int s = 0; s < 64; s += 7) {
            if (p >= end) { bad = true; return 0; }
            const uint8_t b = *p++;
            v |= static_cast<uint64_t>(b & 0x7f) << s;
            if (!(b & 0x80)) return v;
        }
        bad = true;
        return 0;
    }
    int64_t zigzag() { const uint64_t v = varint(); return static_cast<int64_t>(v >> 1) ^ -static_cast<int64_t>(v & 1); }
    uint8_t u8() { if (p >= end) { bad = true; return 0; } return *p++; }
    int32_t i32() {
        if (end - p < 4) { bad = true; return 0; }
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(p[i]) << (8 * i);
        p += 4;
        return static_cast<int32_t>(v);
    }
    std::string bytes() {
        const uint64_t n = varint();
        if (bad || static_cast<uint64_t>(end - p) < n) { bad = true; return {}; }
        std::string s(reinterpret_cast<const char*>(p), static_cast<size_t>(n));
        p += n;
        return s;
    }
};

int64_t fixed(double deg) { return static_cast<int64_t>(std::llround(deg * kUnit)); }


}  // namespace

int cellIndex(double deg, int cellsPerDeg) { return static_cast<int>(std::floor(deg * cellsPerDeg + 1e-9)); }

std::string cellKey(int latIndex, int lonIndex) { return std::to_string(latIndex) + "_" + std::to_string(lonIndex); }

bool parseCellKey(const std::string& key, int& latIndex, int& lonIndex) {
    const size_t u = key.find('_');
    if (u == std::string::npos || u == 0 || u + 1 >= key.size()) return false;
    char* e1 = nullptr;
    char* e2 = nullptr;
    const long a = std::strtol(key.c_str(), &e1, 10);
    const long b = std::strtol(key.c_str() + u + 1, &e2, 10);
    if (e1 != key.c_str() + u || *e2 != '\0') return false;
    latIndex = static_cast<int>(a);
    lonIndex = static_cast<int>(b);
    return true;
}

TileWriter::TileWriter(uint8_t kind, int cellsPerDeg, int latIndex, int lonIndex, const std::vector<FieldDef>& fields)
    : kind_(kind), cellsPerDeg_(cellsPerDeg), lat_(latIndex), lon_(lonIndex), fields_(fields),
      lastX_(fixed(lonIndex * (1.0 / cellsPerDeg))), lastY_(fixed(latIndex * (1.0 / cellsPerDeg))) {}

void TileWriter::add(const Record& r) {
    const double cell = 1.0 / cellsPerDeg_;
    const double south = lat_ * cell, west = lon_ * cell, north = south + cell, east = west + cell;
    int64_t& px = lastX_;   // 앞 레코드 마지막 점에서 이어간다 (첫 레코드는 칸 남서 모서리)
    int64_t& py = lastY_;
    // 같은 자리로 겹친 점 (1e-7° 로 줄여서) 은 뺀다 - 그래서 부분마다 먼저 모은다
    std::vector<std::vector<std::array<int64_t, 2>>> parts;
    parts.reserve(r.parts.size());
    for (const auto& part : r.parts) {
        std::vector<std::array<int64_t, 2>> q;
        q.reserve(part.size());
        for (const LonLat& ll : part) {
            const std::array<int64_t, 2> v{fixed(ll[0]), fixed(ll[1])};
            if (!q.empty() && q.back() == v) continue;
            q.push_back(v);
            const double cosLat = std::cos(ll[1] * 3.14159265358979323846 / 180.0);
            const double dx = ll[0] < west ? west - ll[0] : (ll[0] > east ? ll[0] - east : 0.0);
            const double dy = ll[1] < south ? south - ll[1] : (ll[1] > north ? ll[1] - north : 0.0);
            spill_ = std::max(spill_, std::hypot(dx * cosLat, dy) * kMetersPerDeg);
        }
        if (!q.empty()) parts.push_back(std::move(q));
    }
    putVarint(body_, parts.size());
    for (const auto& q : parts) putVarint(body_, q.size());
    for (const auto& q : parts)
        for (const auto& v : q) {
            putZigzag(body_, v[0] - px);
            putZigzag(body_, v[1] - py);
            px = v[0];
            py = v[1];
        }
    for (size_t i = 0; i < fields_.size(); ++i) {
        static const Value kEmpty;
        const Value& v = i < r.values.size() ? r.values[i] : kEmpty;
        if (fields_[i].type == Text) {
            if (v.empty || v.text.empty()) { putVarint(body_, 0); continue; }
            auto it = strings_.find(v.text);
            if (it == strings_.end()) {
                it = strings_.emplace(v.text, static_cast<uint32_t>(stringList_.size())).first;
                stringList_.push_back(v.text);
            }
            putVarint(body_, it->second + 1);
        } else {
            // 0 = 빈값, 그 밖 = zigzag(정수) + 1
            if (v.empty) { putVarint(body_, 0); continue; }
            const int64_t n = std::llround(v.number * std::pow(10.0, fields_[i].decimals));
            putVarint(body_, ((static_cast<uint64_t>(n) << 1) ^ static_cast<uint64_t>(n >> 63)) + 1);
        }
    }
    ++count_;
}

std::vector<uint8_t> TileWriter::finish() const {
    std::vector<uint8_t> o{'L', 'G', 'T', '1', kVersion, kind_};
    putVarint(o, static_cast<uint64_t>(cellsPerDeg_));
    putI32(o, lat_);
    putI32(o, lon_);
    putVarint(o, fields_.size());
    for (const FieldDef& f : fields_) {
        o.push_back(f.type);
        o.push_back(f.decimals);
        putBytes(o, f.name);
    }
    putVarint(o, stringList_.size());
    for (const std::string& s : stringList_) putBytes(o, s);
    putVarint(o, count_);
    o.insert(o.end(), body_.begin(), body_.end());
    return o;
}

std::vector<uint8_t> encodeGrid(int cellsPerDeg, int latIndex, int lonIndex, const GridData& g) {
    std::vector<uint8_t> o{'L', 'G', 'T', '1', kVersion, Grid};
    putVarint(o, static_cast<uint64_t>(cellsPerDeg));
    putI32(o, latIndex);
    putI32(o, lonIndex);
    putVarint(o, static_cast<uint64_t>(g.rows));
    putVarint(o, static_cast<uint64_t>(g.cols));
    o.push_back(g.decimals);
    const size_t n = static_cast<size_t>(g.rows) * static_cast<size_t>(g.cols);
    for (size_t i = 0; i < n; ++i) {
        const uint16_t v = static_cast<uint16_t>(i < g.values.size() ? g.values[i] : kGridNoData);
        o.push_back(static_cast<uint8_t>(v & 0xff));
        o.push_back(static_cast<uint8_t>(v >> 8));
    }
    return o;
}

bool decode(const uint8_t* data, size_t size, Tile& t, std::string* why) {
    auto fail = [&](const char* m) { if (why) *why = m; return false; };
    if (!data || size < 6 || data[0] != 'L' || data[1] != 'G' || data[2] != 'T' || data[3] != '1') return fail("not an LGT1 tile");
    if (data[4] != kVersion) return fail("unknown tile version");
    Reader r{data + 6, data + size};
    t = Tile{};
    t.kind = data[5];
    t.cellsPerDeg = static_cast<int>(r.varint());
    t.latIndex = r.i32();
    t.lonIndex = r.i32();
    if (r.bad || t.cellsPerDeg <= 0) return fail("bad tile header");
    if (t.kind == Grid) {
        const uint64_t rows = r.varint(), cols = r.varint();
        t.grid.decimals = r.u8();
        if (r.bad || rows < 2 || cols < 2 || rows > 4096 || cols > 4096) return fail("bad grid size");
        const size_t n = static_cast<size_t>(rows * cols);
        if (static_cast<size_t>(r.end - r.p) < n * 2) return fail("grid cut short");
        t.grid.rows = static_cast<int>(rows);
        t.grid.cols = static_cast<int>(cols);
        t.grid.values.resize(n);
        for (size_t i = 0; i < n; ++i) t.grid.values[i] = static_cast<int16_t>(static_cast<uint16_t>(r.p[2 * i] | (r.p[2 * i + 1] << 8)));
        return true;
    }
    const uint64_t nf = r.varint();
    if (nf > 4096) return fail("too many fields");
    for (uint64_t i = 0; i < nf && !r.bad; ++i) {
        FieldDef f;
        f.type = r.u8();
        f.decimals = r.u8();
        f.name = r.bytes();
        t.fields.push_back(std::move(f));
    }
    const uint64_t ns = r.varint();
    if (r.bad || ns > size) return fail("bad string table");
    std::vector<std::string> strings;
    strings.reserve(static_cast<size_t>(ns));
    for (uint64_t i = 0; i < ns && !r.bad; ++i) strings.push_back(r.bytes());
    const uint64_t nr = r.varint();
    if (r.bad || nr > size) return fail("bad record count");
    const double cell = 1.0 / t.cellsPerDeg;
    int64_t px = fixed(t.lonIndex * cell), py = fixed(t.latIndex * cell);
    t.records.resize(static_cast<size_t>(nr));
    for (Record& rec : t.records) {
        const uint64_t np = r.varint();
        if (r.bad || np > size) return fail("bad part count");
        std::vector<uint64_t> counts(static_cast<size_t>(np));
        uint64_t total = 0;
        for (auto& c : counts) { c = r.varint(); total += c; }
        if (r.bad || total > size) return fail("bad point count");
        rec.parts.resize(counts.size());
        for (size_t k = 0; k < counts.size(); ++k) {
            rec.parts[k].resize(static_cast<size_t>(counts[k]));
            for (LonLat& ll : rec.parts[k]) {
                px += r.zigzag();
                py += r.zigzag();
                ll = {static_cast<double>(px) / kUnit, static_cast<double>(py) / kUnit};
            }
        }
        rec.values.resize(t.fields.size());
        for (size_t i = 0; i < t.fields.size(); ++i) {
            const uint64_t v = r.varint();
            Value& out = rec.values[i];
            if (v == 0) continue;
            out.empty = false;
            if (t.fields[i].type == Text) {
                if (v - 1 >= strings.size()) return fail("bad string index");
                out.text = strings[static_cast<size_t>(v - 1)];
            } else {
                const uint64_t z = v - 1;
                const int64_t n = static_cast<int64_t>(z >> 1) ^ -static_cast<int64_t>(z & 1);
                out.number = static_cast<double>(n) / std::pow(10.0, t.fields[i].decimals);
            }
        }
        if (r.bad) return fail("tile cut short");
    }
    return true;
}

bool gridValue(const Tile& t, double lon, double lat, double& value) {
    const GridData& g = t.grid;
    if (t.kind != Grid || g.rows < 2 || g.cols < 2 || g.values.size() < static_cast<size_t>(g.rows) * g.cols) return false;
    const double cell = 1.0 / t.cellsPerDeg;
    const double fx = (lon - t.lonIndex * cell) / cell * (g.cols - 1);
    const double fy = ((t.latIndex + 1) * cell - lat) / cell * (g.rows - 1);
    const double eps = 1e-6;
    if (fx < -eps || fy < -eps || fx > g.cols - 1 + eps || fy > g.rows - 1 + eps) return false;
    const int c0 = std::clamp(static_cast<int>(std::floor(fx)), 0, g.cols - 2);
    const int r0 = std::clamp(static_cast<int>(std::floor(fy)), 0, g.rows - 2);
    const double tx = std::clamp(fx - c0, 0.0, 1.0), ty = std::clamp(fy - r0, 0.0, 1.0);
    const double scale = std::pow(10.0, -g.decimals);
    const int16_t v[4] = {g.values[static_cast<size_t>(r0) * g.cols + c0], g.values[static_cast<size_t>(r0) * g.cols + c0 + 1],
                          g.values[static_cast<size_t>(r0 + 1) * g.cols + c0], g.values[static_cast<size_t>(r0 + 1) * g.cols + c0 + 1]};
    const double w[4] = {(1 - tx) * (1 - ty), tx * (1 - ty), (1 - tx) * ty, tx * ty};
    double sum = 0.0, avg = 0.0;
    int have = 0;
    for (int i = 0; i < 4; ++i) {
        if (v[i] == kGridNoData) continue;
        sum += w[i] * v[i];
        avg += v[i];
        ++have;
    }
    if (!have) return false;
    value = (have == 4 ? sum : avg / have) * scale;
    return true;
}



}  // namespace lot_geo
