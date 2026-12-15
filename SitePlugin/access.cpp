// 교통 — access.h 설명
#include "access.h"

#include "ground.h"   // to4326
#include "shops.h"    // lonLatTo5186

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>

namespace site::access {

namespace fs = std::filesystem;

namespace {
    int32_t le32(const unsigned char* p) { return static_cast<int32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24)); }
    int32_t be32(const unsigned char* p) { return static_cast<int32_t>((static_cast<uint32_t>(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3]); }
    double ledbl(const unsigned char* p) { double d; std::memcpy(&d, p, 8); return d; }
    std::string readSmall(const fs::path& p) {
        std::ifstream f(p, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    }
    std::string trimField(const char* p, std::size_t n) {
        std::string s(p, n);
        while (!s.empty() && (s.back() == ' ' || s.back() == '\0')) s.pop_back();
        std::size_t a = 0;
        while (a < s.size() && s[a] == ' ') ++a;
        return s.substr(a);
    }
    bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
    std::string kmText(double m) {
        char b[32];
        if (m >= 1000) std::snprintf(b, sizeof b, "%.1f km", m / 1000.0);
        else std::snprintf(b, sizeof b, "%.0f m", m);
        return b;
    }
}

std::vector<Feature> featuresWithin(const std::string& shp, double cx, double cy, double r, const std::vector<std::string>& keep,
                                    const std::atomic<bool>* cancel, std::string* err) {
    std::vector<Feature> out;
    const fs::path sp = fs::u8path(shp);
    fs::path dp = sp, pp = sp, cp = sp;
    dp.replace_extension(".dbf");
    pp.replace_extension(".prj");
    cp.replace_extension(".cpg");
    const std::string prj = readSmall(pp);
    const bool geographic = prj.empty() || prj.rfind("GEOGCS", 0) == 0;
    const std::string cpg = readSmall(cp);
    const bool utf8 = cpg.empty() || has(cpg, "UTF") || has(cpg, "utf");
    double bx0 = cx - r, by0 = cy - r, bx1 = cx + r, by1 = cy + r;
    if (geographic) {
        double lon = 0, lat = 0;
        site::ground::to4326(cx, cy, lon, lat);
        const double dLat = r * 1.1 / 110900.0, dLon = r * 1.1 / (111320.0 * std::cos(lat * 3.14159265358979 / 180.0));
        bx0 = lon - dLon; bx1 = lon + dLon; by0 = lat - dLat; by1 = lat + dLat;
    }
    std::ifstream f(sp, std::ios::binary);
    if (!f) { if (err) *err = "못 엶: " + sp.filename().u8string(); return out; }
    std::vector<unsigned char> buf;
    std::size_t at = 0, have = 0;
    auto ensure = [&](std::size_t n) -> bool {
        if (have - at >= n) return true;
        const std::size_t keepN = have - at;
        std::vector<unsigned char> nb(std::max<std::size_t>(n, 8u << 20) + keepN);
        std::memcpy(nb.data(), buf.data() + at, keepN);
        f.read(reinterpret_cast<char*>(nb.data() + keepN), static_cast<std::streamsize>(nb.size() - keepN));
        have = keepN + static_cast<std::size_t>(f.gcount());
        buf.swap(nb);
        at = 0;
        return have >= n;
    };
    if (!ensure(100) || be32(buf.data()) != 9994) { if (err) *err = "SHP 머리가 이상함: " + sp.filename().u8string(); return out; }
    at = 100;
    struct Hit { uint32_t rec; Feature f; };
    std::vector<Hit> hits;
    std::size_t seen = 0;
    while (ensure(8)) {
        const uint32_t no = static_cast<uint32_t>(be32(buf.data() + at));
        const std::size_t len = static_cast<std::size_t>(be32(buf.data() + at + 4)) * 2;
        at += 8;
        if (!ensure(len)) break;
        const unsigned char* bb = buf.data() + at;
        at += len;
        if ((++seen & 0xFFFF) == 0 && cancel && cancel->load()) break;
        if (len < 4) continue;
        const int type = le32(bb) % 10;
        Feature ft;
        if (type == 1 && len >= 20) {   // 점
            double x = ledbl(bb + 4), y = ledbl(bb + 12);
            if (x < bx0 || x > bx1 || y < by0 || y > by1) continue;
            if (geographic) lonLatTo5186(x, y, x, y);
            ft.x = x; ft.y = y;
        } else if (type == 5 && len >= 44) {   // 면 — 바깥 고리들 넓이 합, 가운데 = 꼭짓점 평균
            const double x0 = ledbl(bb + 4), y0 = ledbl(bb + 12), x1 = ledbl(bb + 20), y1 = ledbl(bb + 28);
            if (x1 < bx0 || x0 > bx1 || y1 < by0 || y0 > by1) continue;
            const int np = le32(bb + 36), npt = le32(bb + 40);
            if (np <= 0 || npt < 3 || 44 + static_cast<std::size_t>(np) * 4 + static_cast<std::size_t>(npt) * 16 > len) continue;
            double sx = 0, sy = 0, area = 0;
            int n = 0;
            for (int k = 0; k < np; ++k) {
                const int s0 = le32(bb + 44 + k * 4), e = k + 1 < np ? le32(bb + 44 + (k + 1) * 4) : npt;
                std::vector<std::pair<double, double>> ring;
                for (int q = s0; q < e && q < npt; ++q) {
                    const unsigned char* p = bb + 44 + np * 4 + static_cast<std::size_t>(q) * 16;
                    double x = ledbl(p), y = ledbl(p + 8);
                    if (geographic) lonLatTo5186(x, y, x, y);
                    ring.push_back({x, y});
                }
                if (ring.size() < 3) continue;
                double a2 = 0;
                for (std::size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++) a2 += ring[j].first * ring[i].second - ring[i].first * ring[j].second;
                area += -a2 / 2;   // 바깥 고리(시계 방향) +, 구멍 −
                if (a2 < 0) for (const auto& p : ring) { sx += p.first; sy += p.second; ++n; }
            }
            if (n == 0) continue;
            ft.x = sx / n; ft.y = sy / n; ft.area = std::max(0.0, area);
        } else continue;
        ft.dist = std::hypot(ft.x - cx, ft.y - cy);
        if (ft.dist > r) continue;
        hits.push_back({no, std::move(ft)});
    }
    if (hits.empty()) return out;
    std::ifstream d(dp, std::ios::binary);
    unsigned char dh[32];
    int offClass = -1, lenClass = 0, offName = -1, lenName = 0, offArea = -1, lenArea = 0;   // area_m2 = 칸 방식 주차장 면의 넓이(자리는 점)
    uint32_t headLen = 0, recLen = 0, count = 0;
    if (d && d.read(reinterpret_cast<char*>(dh), 32)) {
        count = static_cast<uint32_t>(le32(dh + 4));
        headLen = static_cast<uint32_t>(dh[8] | (dh[9] << 8));
        recLen = static_cast<uint32_t>(dh[10] | (dh[11] << 8));
        int off = 1;
        unsigned char fd[32];
        while (d.read(reinterpret_cast<char*>(fd), 1) && fd[0] != 0x0D && d.read(reinterpret_cast<char*>(fd + 1), 31)) {
            const std::string nm = trimField(reinterpret_cast<const char*>(fd), 11);
            if (nm == "fclass") { offClass = off; lenClass = fd[16]; }
            else if (nm == "name") { offName = off; lenName = fd[16]; }
            else if (nm == "area_m2") { offArea = off; lenArea = fd[16]; }
            off += fd[16];
        }
    }
    std::vector<char> row(recLen + 1);
    for (auto& h : hits) {
        if (recLen && h.rec >= 1 && h.rec <= count) {
            d.clear();
            d.seekg(static_cast<std::streamoff>(headLen) + static_cast<std::streamoff>(h.rec - 1) * recLen);
            if (d.read(row.data(), recLen)) {
                if (offClass > 0) h.f.fclass = trimField(row.data() + offClass, static_cast<std::size_t>(lenClass));
                if (offName > 0) {
                    h.f.name = trimField(row.data() + offName, static_cast<std::size_t>(lenName));
                    if (!utf8) h.f.name = cp949ToUtf8(h.f.name);
                }
                if (offArea > 0 && h.f.area <= 0) h.f.area = std::max(0.0, std::atof(trimField(row.data() + offArea, static_cast<std::size_t>(lenArea)).c_str()));
            }
        }
        if (!keep.empty() && std::find(keep.begin(), keep.end(), h.f.fclass) == keep.end()) continue;
        out.push_back(std::move(h.f));
    }
    return out;
}

std::string findParkingCsv(const std::vector<std::string>& folders) {
    std::string best;
    for (const auto& d : folders) {
        std::error_code ec;
        const fs::path root = fs::u8path(d);
        if (!fs::is_directory(root, ec)) continue;
        for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
            if (ec) break;
            if (it.depth() > 2) { it.disable_recursion_pending(); continue; }
            const std::string fn = it->path().filename().u8string();
            if (fn.rfind("전국주차장정보표준데이터", 0) != 0 || it->path().extension() != ".csv") continue;
            if (best.empty() || fs::u8path(best).filename().u8string() < fn) best = it->path().u8string();
        }
    }
    return best;
}

namespace {
    std::vector<std::string> csvRow(const std::string& line) {
        std::vector<std::string> out;
        std::string cur;
        bool q = false;
        for (std::size_t i = 0; i < line.size(); ++i) {
            const char ch = line[i];
            if (q) {
                if (ch == '"' && i + 1 < line.size() && line[i + 1] == '"') { cur += '"'; ++i; }
                else if (ch == '"') q = false;
                else cur += ch;
            } else if (ch == '"') q = true;
            else if (ch == ',') { out.push_back(cur); cur.clear(); }
            else if (ch != '\r') cur += ch;
        }
        out.push_back(cur);
        return out;
    }
    // 공공 주차장 — (cx,cy) 반경 r 안: 이름 · 면수 · 자리
    struct PublicLot { std::string name, kind; double x, y, spaces, dist; };
    std::vector<PublicLot> publicLotsWithin(const std::string& csv, double cx, double cy, double r, std::string* err) {
        std::vector<PublicLot> out;
        std::ifstream f(fs::u8path(csv), std::ios::binary);
        if (!f) { if (err) *err = "주차장 CSV 를 못 엶"; return out; }
        std::string line;
        if (!std::getline(f, line)) return out;
        if (line.rfind("\xEF\xBB\xBF", 0) == 0) line.erase(0, 3);
        const auto head = csvRow(line);
        auto col = [&](const char* n) { for (std::size_t i = 0; i < head.size(); ++i) if (head[i] == n) return static_cast<int>(i); return -1; };
        const int cName = col("주차장명"), cSe = col("주차장구분"), cType = col("주차장유형"), cN = col("주차구획수"), cLat = col("위도"), cLon = col("경도");
        if (cLat < 0 || cLon < 0 || cN < 0) { if (err) *err = "주차장 CSV 칸(위도·경도·주차구획수)이 없음"; return out; }
        double lon0, lat0;
        site::ground::to4326(cx, cy, lon0, lat0);
        const double dLat = r * 1.2 / 110900.0, dLon = r * 1.2 / (111320.0 * std::cos(lat0 * 3.14159265358979 / 180.0));
        while (std::getline(f, line)) {
            const auto v = csvRow(line);
            if (static_cast<int>(v.size()) <= std::max({cLat, cLon, cN})) continue;
            const double lat = std::atof(v[cLat].c_str()), lon = std::atof(v[cLon].c_str());
            if (std::fabs(lat - lat0) > dLat || std::fabs(lon - lon0) > dLon) continue;
            double x, y;
            lonLatTo5186(lon, lat, x, y);
            const double d = std::hypot(x - cx, y - cy);
            if (d > r) continue;
            const double n = std::atof(v[cN].c_str());
            std::string kind = cSe >= 0 ? v[cSe] : std::string();
            if (cType >= 0 && !v[cType].empty()) kind += (kind.empty() ? "" : " ") + v[cType];
            out.push_back({cName >= 0 ? v[cName] : std::string(), kind, x, y, n > 0 ? n : kPointSpaces, d});
        }
        return out;
    }
}

bool isParkingBuilding(const std::string& usage, const std::string& name) {
    if (has(name, "정비") || has(name, "세차") || has(name, "주유") || has(name, "충전") || has(name, "검사")) return false;
    if (has(name, "주차")) return true;
    return has(usage, "주차");
}

mj::Value toJson(const Scan& s) {
    mj::Value j = mj::Value::object();
    j.set("v", mj::Value::of(1.0));
    if (s.transit) {
        mj::Value t = mj::Value::object();
        t.set("bus", mj::Value::of(static_cast<double>(s.bus)));
        t.set("busNearest", mj::Value::of(std::round(s.busNearest)));
        t.set("busName", mj::Value::of(s.busName));
        t.set("rail", mj::Value::of(std::round(s.rail)));
        t.set("railName", mj::Value::of(s.railName));
        j.set("transit", std::move(t));
    }
    if (s.parking) {
        mj::Value p = mj::Value::object();
        p.set("spaces", mj::Value::of(std::round(s.spaces)));
        p.set("lots", mj::Value::of(static_cast<double>(s.lots)));
        p.set("garages", mj::Value::of(static_cast<double>(s.garages)));
        p.set("public", mj::Value::of(static_cast<double>(s.publicLots)));
        p.set("nearest", mj::Value::of(std::round(s.nearestLot)));
        p.set("nearestName", mj::Value::of(s.nearestLotName));
        j.set("parking", std::move(p));
    }
    if (s.hill) {
        mj::Value h = mj::Value::object();
        h.set("zSite", mj::Value::of(std::round(s.zSite * 10) / 10));
        h.set("zMean", mj::Value::of(std::round(s.zMean * 10) / 10));
        h.set("climb", mj::Value::of(std::round(s.climb * 10) / 10));
        h.set("slope", mj::Value::of(std::round(s.slope * 10) / 10));
        j.set("hill", std::move(h));
    }
    j.set("sources", mj::Value::of(s.sources));
    return j;
}

Scan measure(const Sources& src, double cx, double cy, double radius, const std::atomic<bool>* cancel, std::string* err) {
    Scan s;
    std::vector<std::string> used;
    std::string e;
    // 대중교통
    if (!src.transport.empty()) {
        const auto fs_ = featuresWithin(src.transport, cx, cy, kRailZero * 2,
                                        {"bus_stop", "bus_station", "railway_station", "railway_halt", "tram_stop"}, cancel, &e);
        if (e.empty()) {
            s.transit = true;
            for (const auto& f : fs_) {
                if (f.fclass == "bus_stop" || f.fclass == "bus_station") {
                    if (f.dist <= kBusR) ++s.bus;
                    if (s.busNearest < 0 || f.dist < s.busNearest) { s.busNearest = f.dist; s.busName = f.name; }
                } else if (s.rail < 0 || f.dist < s.rail) {
                    s.rail = f.dist;
                    s.railName = f.name;
                }
            }
            used.push_back("오픈스트리트맵 정류장·역");
        } else if (err) *err += (err->empty() ? "" : " · ") + e;
    }
    // 주차 — 공공 자료(주차구획수) + 오픈스트리트맵 주차장(면 = 넓이, 점 = kPointSpaces) + 주차 건물(연면적). 같은 자리(kSameLot)면 큰 쪽만
    struct Lot { double x, y, spaces, dist; std::string name; int src = 0; };   // src: 0 공공 · 1 오픈스트리트맵 · 2 건물 — 같은 자료끼리는 안 합친다
    std::vector<Lot> lots;
    bool anyPark = false;
    auto addLot = [&](const Lot& l) {
        for (auto& o : lots)
            if (o.src != l.src && std::hypot(o.x - l.x, o.y - l.y) < kSameLot) { if (l.spaces > o.spaces) { o.spaces = l.spaces; if (!l.name.empty()) o.name = l.name; } return false; }
        lots.push_back(l);
        return true;
    };
    if (!src.parkCsv.empty()) {
        e.clear();
        const auto pl = publicLotsWithin(src.parkCsv, cx, cy, kParkR, &e);
        if (e.empty()) {
            anyPark = true;
            for (const auto& p : pl) { addLot({p.x, p.y, p.spaces, p.dist, p.name + (p.kind.empty() ? "" : "(" + p.kind + ")")}); ++s.publicLots; }
            used.push_back("전국주차장정보표준데이터");
        } else if (err) *err += (err->empty() ? "" : " · ") + e;
    }
    const std::vector<std::string> parkCls = {"parking", "parking_multistorey", "parking_underground"};
    for (const std::string* file : {&src.parkAreas, &src.parkPoints}) {
        if (file->empty()) continue;
        e.clear();
        const auto fs_ = featuresWithin(*file, cx, cy, kParkR, parkCls, cancel, &e);
        if (!e.empty()) { if (err) *err += (err->empty() ? "" : " · ") + e; continue; }
        anyPark = true;
        for (const auto& f : fs_) {
            const double sp = f.area > 0 ? f.area / kM2PerSpace : kPointSpaces;
            if (addLot({f.x, f.y, sp, f.dist, f.name, 1})) ++s.lots;
        }
    }
    if (anyPark) used.push_back("오픈스트리트맵 주차장");
    if (!src.buildings.empty()) {
        e.clear();
        const auto bs = buildingsWithin(src.buildings, cx, cy, kParkR, cancel, &e);
        if (e.empty() || !bs.empty()) {
            int g = 0;
            for (const auto& b : bs) {
                if (!isParkingBuilding(b.usage, b.name) || b.area <= 0) continue;
                addLot({b.cx, b.cy, b.area / kM2PerSpace, b.dist, b.name.empty() ? std::string("주차 건물") : b.name, 2});
                ++g;
            }
            s.garages = g;
            anyPark = true;
            used.push_back("건물 자료 주차 건물");
        }
    }
    if (anyPark) {
        s.parking = true;
        for (const auto& l : lots) {
            s.spaces += l.spaces;
            if (s.nearestLot < 0 || l.dist < s.nearestLot) { s.nearestLot = l.dist; s.nearestLotName = l.name; }
        }
    }
    // 언덕 — 후보지 땅이 둘레(반경 안, 최대 1 km) 평균보다 얼마나 높나 + kBusR 안 평균 경사(±40 m 로 잼)
    if (src.ground && !src.ground->empty()) {
        auto Z = [&](double x, double y, double& z) {
            double lon, lat;
            site::ground::to4326(x, y, lon, lat);
            return src.ground->atLonLat(lon, lat, z);
        };
        double z = 0, zs = 0;
        int n = 0;
        for (const auto& d : {std::pair<double, double>{0, 0}, {20, 0}, {-20, 0}, {0, 20}, {0, -20}})
            if (Z(cx + d.first, cy + d.second, z)) { zs += z; ++n; }
        if (n > 0) {
            s.zSite = zs / n;
            const double R = std::clamp(radius, 300.0, 1000.0), st = R / 12;
            double zm = 0;
            int m = 0;
            for (double dy = -R; dy <= R + 1e-6; dy += st)
                for (double dx = -R; dx <= R + 1e-6; dx += st)
                    if (dx * dx + dy * dy <= R * R && Z(cx + dx, cy + dy, z)) { zm += z; ++m; }
            s.zMean = m > 0 ? zm / m : s.zSite;
            s.climb = s.zSite - s.zMean;
            // 가운데 값(중앙값) — 평균은 둘레의 산·공원 비탈(사람이 안 다니는 곳)에 끌려 평지 동네도 9~11 % 로 나왔다
            std::vector<double> sls;
            constexpr double h = 100;   // ±40 m 로 재면 땅 높이 자료의 자잘한 들쭉날쭉(건물 지운 자리)까지 경사로 잡힌다
            for (double dy = -kBusR; dy <= kBusR + 1e-6; dy += 50)
                for (double dx = -kBusR; dx <= kBusR + 1e-6; dx += 50) {
                    if (dx * dx + dy * dy > kBusR * kBusR) continue;
                    double a, b, c, d;
                    if (!Z(cx + dx + h, cy + dy, a) || !Z(cx + dx - h, cy + dy, b) || !Z(cx + dx, cy + dy + h, c) || !Z(cx + dx, cy + dy - h, d)) continue;
                    sls.push_back(std::hypot((a - b) / (2 * h), (c - d) / (2 * h)) * 100);
                }
            if (!sls.empty()) {
                std::nth_element(sls.begin(), sls.begin() + sls.size() / 2, sls.end());
                s.slope = sls[sls.size() / 2];
            }
            s.hill = true;
            used.push_back("땅 높이");
        }
    }
    for (const auto& u : used) s.sources += (s.sources.empty() ? "" : " · ") + u;
    return s;
}

double transitScore(const mj::Value& a) {
    const mj::Value* t = a.get("transit");
    if (!t) return -1;
    const double bus = std::clamp(t->num("bus") / kBusFull, 0.0, 1.0);
    const double r = t->num("rail", -1);
    const double rail = r < 0 ? 0.0 : std::clamp((kRailZero - r) / (kRailZero - kRailFull), 0.0, 1.0);
    return 0.6 * bus + 0.4 * rail;
}
double parkingScore(const mj::Value& a) {
    const mj::Value* p = a.get("parking");
    if (!p) return -1;
    return std::clamp(p->num("spaces") / kParkFull, 0.0, 1.0);
}
double hillExtraWalk(const mj::Value& a) {
    const mj::Value* h = a.get("hill");
    if (!h) return 0;
    return std::max(0.0, h->num("climb")) * kClimbWalk + std::max(0.0, h->num("slope") - kSlopeFree) * kSlopeWalk;
}
double hillScore(const mj::Value& a) {
    if (!a.get("hill")) return -1;
    return std::clamp(1.0 - hillExtraWalk(a) / kHillZero, 0.0, 1.0);
}
double score(const mj::Value& a) {
    double w = 0, v = 0;
    const double parts[3][2] = {{transitScore(a), 0.4}, {parkingScore(a), 0.3}, {hillScore(a), 0.3}};
    for (const auto& p : parts) if (p[0] >= 0) { v += p[0] * p[1]; w += p[1]; }
    return w > 0 ? v / w : -1;
}

std::string summary(const mj::Value& a) {
    std::string s;
    auto add = [&](const std::string& t) { s += (s.empty() ? "" : " · ") + t; };
    if (const mj::Value* t = a.get("transit")) {
        add("버스 정류장 " + std::to_string(static_cast<int>(t->num("bus"))) + "곳(" + kmText(kBusR) + " 안)");
        const double r = t->num("rail", -1);
        if (r >= 0) add((t->str("railName").empty() ? std::string("역") : t->str("railName")) + " " + kmText(r));
        else add("역 " + kmText(kRailZero * 2) + " 안 없음");
    }
    if (const mj::Value* p = a.get("parking")) {
        const double n = p->num("spaces");
        if (n > 0) {
            char b[64];
            std::snprintf(b, sizeof b, "주차 약 %.0f면(%s 안)", n, kmText(kParkR).c_str());
            add(b);
        } else add("주차장 " + kmText(kParkR) + " 안 없음");
    }
    if (const mj::Value* h = a.get("hill")) {
        const double c = h->num("climb"), sl = h->num("slope");
        char b[96];
        if (c >= 1) std::snprintf(b, sizeof b, "둘레보다 %.0f m 높음 · 경사 %.0f%%", c, sl);
        else std::snprintf(b, sizeof b, "언덕 없음 · 경사 %.0f%%", sl);
        add(b);
    }
    return s;
}

}  // namespace site::access
