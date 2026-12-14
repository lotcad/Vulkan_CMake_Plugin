// 후보지 지도 도로 — roads.h 설명
#include "roads.h"

#include "shops.h"        // lonLatTo5186
#include "shp_search.h"   // cp949ToUtf8

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>

namespace site {

namespace fs = std::filesystem;

namespace {
    int32_t le32(const unsigned char* p) { return static_cast<int32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24)); }
    int32_t be32(const unsigned char* p) { return static_cast<int32_t>((static_cast<uint32_t>(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3]); }
    double ledbl(const unsigned char* p) { double d; std::memcpy(&d, p, 8); return d; }   // 맥·윈도·리눅스 모두 작은 끝

    std::string readSmall(const fs::path& p) {
        std::ifstream f(p, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    }

    int roadClass(std::string fc) {
        if (const auto u = fc.find("_link"); u != std::string::npos) fc.erase(u);
        static const std::map<std::string, int> m = {
            {"motorway", 0}, {"trunk", 0}, {"primary", 1}, {"secondary", 2}, {"tertiary", 3},
            {"residential", 4}, {"unclassified", 4}, {"living_street", 4}, {"road", 4},
            {"service", 5},
            {"pedestrian", 6}, {"footway", 6}, {"path", 6}, {"steps", 6}, {"cycleway", 6}, {"bridleway", 6}, {"track", 6},
        };
        if (fc.rfind("track", 0) == 0) return 6;
        const auto it = m.find(fc);
        return it == m.end() ? 4 : it->second;
    }

    std::string trimField(const char* p, std::size_t n) {
        std::string s(p, n);
        while (!s.empty() && (s.back() == ' ' || s.back() == '\0')) s.pop_back();
        std::size_t a = 0;
        while (a < s.size() && s[a] == ' ') ++a;
        return s.substr(a);
    }

    // EPSG:5186 m → 경위도(뉴턴으로 lonLatTo5186 을 거꾸로 푼다)
    void to4326(double x, double y, double& lon, double& lat) {
        lat = 38.0 + (y - 600000.0) / 110900.0;
        lon = 127.0 + (x - 200000.0) / 88700.0;
        for (int i = 0; i < 6; ++i) {
            double px, py, x2, y2, x3, y3;
            lonLatTo5186(lon, lat, px, py);
            lonLatTo5186(lon + 1e-4, lat, x2, y2);
            lonLatTo5186(lon, lat + 1e-4, x3, y3);
            const double a = (x2 - px) / 1e-4, b = (x3 - px) / 1e-4, c = (y2 - py) / 1e-4, d = (y3 - py) / 1e-4, det = a * d - b * c;
            if (std::fabs(det) < 1e-9) break;
            const double ex = x - px, ey = y - py;
            lon += (d * ex - b * ey) / det;
            lat += (-c * ex + a * ey) / det;
        }
    }

    // 점 p 에서 선분 ab 까지 거리
    double segDist(double px, double py, double ax, double ay, double bx, double by) {
        const double dx = bx - ax, dy = by - ay, L = dx * dx + dy * dy;
        double t = L > 0 ? ((px - ax) * dx + (py - ay) * dy) / L : 0;
        t = std::clamp(t, 0.0, 1.0);
        return std::hypot(px - (ax + t * dx), py - (ay + t * dy));
    }
}

std::string findRoadFile(const std::vector<std::string>& folders) { return findOsmFile(folders, "gis_osm_roads_free_1.shp"); }

std::string findOsmFile(const std::vector<std::string>& folders, const std::string& fileName) {
    for (const auto& d : folders) {
        std::error_code ec;
        const fs::path root = fs::u8path(d);
        if (!fs::is_directory(root, ec)) continue;
        for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
            if (ec) break;
            if (it.depth() > 2) { it.disable_recursion_pending(); continue; }
            const fs::path p = it->path();
            if (p.filename() != fs::u8path(fileName)) continue;
            fs::path dbf = p, shx = p;
            dbf.replace_extension(".dbf");
            shx.replace_extension(".shx");
            if (fs::exists(dbf, ec) && fs::exists(shx, ec)) return p.u8string();
        }
    }
    return {};
}

std::vector<Road> roadsWithin(const std::string& shp, double cx, double cy, double r, int maxClass,
                              const std::vector<RoadDetail>& detail, const std::atomic<bool>* cancel, std::string* err) {
    std::vector<Road> out;
    const fs::path sp = fs::u8path(shp);
    fs::path dp = sp, pp = sp, cp = sp;
    dp.replace_extension(".dbf");
    pp.replace_extension(".prj");
    cp.replace_extension(".cpg");
    const std::string prj = readSmall(pp);
    const bool geographic = prj.empty() || prj.rfind("GEOGCS", 0) == 0;   // 오픈스트리트맵 = 경위도
    if (!geographic && prj.find("Central_Belt_2010") == std::string::npos && prj.find("5186") == std::string::npos) {
        if (err) *err = "도로 자료 좌표계를 모릅니다(경위도나 EPSG:5186 이어야 함)";
        return out;
    }
    const std::string cpg = readSmall(cp);
    const bool utf8 = cpg.empty() || cpg.find("UTF") != std::string::npos || cpg.find("utf") != std::string::npos;

    // 찾을 상자 — 경위도 자료면 원을 경위도 상자로(뉴턴으로 중심을 거꾸로 푼 뒤 여유 10 %)
    double bx0 = cx - r, by0 = cy - r, bx1 = cx + r, by1 = cy + r;
    if (geographic) {
        double lon = 0, lat = 0;
        to4326(cx, cy, lon, lat);
        const double dLat = r * 1.1 / 110900.0, dLon = r * 1.1 / (111320.0 * std::cos(lat * 3.14159265358979 / 180.0));
        bx0 = lon - dLon; bx1 = lon + dLon; by0 = lat - dLat; by1 = lat + dLat;
    }

    // 큰 덩어리(8 MB)로 차례로 읽으며 레코드를 판다 — 레코드마다 건너뛰면(seekg) 버퍼를 버려 수십 초 걸린다
    std::ifstream f(sp, std::ios::binary);
    if (!f) { if (err) *err = "도로 .shp 를 못 엶"; return out; }
    std::vector<unsigned char> buf;
    std::size_t at = 0, have = 0;
    auto ensure = [&](std::size_t n) -> bool {   // buf[at..at+n) 이 차도록
        if (have - at >= n) return true;
        const std::size_t keep = have - at;
        std::vector<unsigned char> nb(std::max<std::size_t>(n, 8u << 20) + keep);
        std::memcpy(nb.data(), buf.data() + at, keep);
        f.read(reinterpret_cast<char*>(nb.data() + keep), static_cast<std::streamsize>(nb.size() - keep));
        have = keep + static_cast<std::size_t>(f.gcount());
        buf.swap(nb);
        at = 0;
        return have >= n;
    };
    if (!ensure(100) || be32(buf.data()) != 9994) { if (err) *err = "도로 .shp 머리가 이상함"; return out; }
    const int type = le32(buf.data() + 32);
    if (type % 10 != 3) { if (err) *err = "도로 .shp 가 선 자료가 아님"; return out; }
    at = 100;

    struct Hit { uint32_t rec; std::vector<std::vector<std::pair<double, double>>> runs; };
    std::vector<Hit> hits;
    std::vector<unsigned char> rec;
    std::size_t seen = 0;
    while (ensure(8)) {
        const uint32_t no = static_cast<uint32_t>(be32(buf.data() + at));
        const std::size_t len = static_cast<std::size_t>(be32(buf.data() + at + 4)) * 2;
        at += 8;
        if (!ensure(len)) break;
        const unsigned char* bb = buf.data() + at;
        at += len;
        if ((++seen & 0xFFFF) == 0 && cancel && cancel->load()) break;
        if (len < 44 || le32(bb) % 10 != 3) continue;
        const double x0 = ledbl(bb + 4), y0 = ledbl(bb + 12), x1 = ledbl(bb + 20), y1 = ledbl(bb + 28);
        if (x1 < bx0 || x0 > bx1 || y1 < by0 || y0 > by1) continue;
        rec.assign(bb, bb + len);
        if (cancel && cancel->load()) break;
        const int np = le32(rec.data() + 36), npt = le32(rec.data() + 40);
        if (np <= 0 || npt <= 1 || 44 + np * 4 + static_cast<std::size_t>(npt) * 16 > len) continue;
        Hit h{no, {}};
        for (int k = 0; k < np; ++k) {
            const int s = le32(rec.data() + 44 + k * 4), e = k + 1 < np ? le32(rec.data() + 44 + (k + 1) * 4) : npt;
            std::vector<std::pair<double, double>> pts;
            for (int q = s; q < e && q < npt; ++q) {
                const unsigned char* p = rec.data() + 44 + np * 4 + q * 16;
                double x = ledbl(p), y = ledbl(p + 8);
                if (geographic) lonLatTo5186(x, y, x, y);
                pts.push_back({x, y});
            }
            // 원에 닿는 선분이 이어진 조각들만
            std::vector<std::pair<double, double>> run;
            for (std::size_t q = 1; q < pts.size(); ++q) {
                const bool in = segDist(cx, cy, pts[q - 1].first, pts[q - 1].second, pts[q].first, pts[q].second) <= r;
                if (in) {
                    if (run.empty()) run.push_back(pts[q - 1]);
                    run.push_back(pts[q]);
                } else if (!run.empty()) { h.runs.push_back(std::move(run)); run.clear(); }
            }
            if (run.size() >= 2) h.runs.push_back(std::move(run));
        }
        if (!h.runs.empty()) hits.push_back(std::move(h));
    }
    if (hits.empty()) return out;

    // 속성(.dbf) — 맞은 레코드만 찾아 읽는다
    std::ifstream d(dp, std::ios::binary);
    unsigned char dh[32];
    int offClass = -1, lenClass = 0, offName = -1, lenName = 0, offTunnel = -1;
    uint32_t headLen = 0, recLen = 0, count = 0;
    if (d && d.read(reinterpret_cast<char*>(dh), 32)) {
        count = static_cast<uint32_t>(le32(dh + 4));
        headLen = static_cast<uint32_t>(dh[8] | (dh[9] << 8));
        recLen = static_cast<uint32_t>(dh[10] | (dh[11] << 8));
        int off = 1;
        unsigned char fd[32];
        while (d.read(reinterpret_cast<char*>(fd), 1) && fd[0] != 0x0D && d.read(reinterpret_cast<char*>(fd + 1), 31)) {
            const std::string nm = trimField(reinterpret_cast<const char*>(fd), 11);
            const int fl = fd[16];
            if (nm == "fclass") { offClass = off; lenClass = fl; }
            else if (nm == "name") { offName = off; lenName = fl; }
            else if (nm == "tunnel") offTunnel = off;
            off += fl;
        }
    }
    std::vector<char> row(recLen + 1);
    for (auto& h : hits) {
        int cls = 4;
        std::string name;
        if (recLen && h.rec >= 1 && h.rec <= count) {
            d.clear();
            d.seekg(static_cast<std::streamoff>(headLen) + static_cast<std::streamoff>(h.rec - 1) * recLen);
            if (d.read(row.data(), recLen)) {
                if (offTunnel > 0 && row[offTunnel] == 'T') continue;   // 굴은 땅 위에 안 그린다
                if (offClass > 0) cls = roadClass(trimField(row.data() + offClass, static_cast<std::size_t>(lenClass)));
                if (offName > 0) {
                    name = trimField(row.data() + offName, static_cast<std::size_t>(lenName));
                    if (!utf8) name = cp949ToUtf8(name);
                }
            }
        }
        if (cls <= maxClass) {
            for (auto& run : h.runs) out.push_back(Road{cls, name, std::move(run)});
            continue;
        }
        // 작은 길 — 후보지 원 안에 드는 선분만 이어서
        for (const auto& run : h.runs) {
            std::vector<std::pair<double, double>> part;
            for (std::size_t q = 1; q < run.size(); ++q) {
                bool in = false;
                for (const auto& dd : detail)
                    if (segDist(dd.cx, dd.cy, run[q - 1].first, run[q - 1].second, run[q].first, run[q].second) <= dd.r) { in = true; break; }
                if (in) {
                    if (part.empty()) part.push_back(run[q - 1]);
                    part.push_back(run[q]);
                } else if (!part.empty()) { out.push_back(Road{cls, name, std::move(part)}); part.clear(); }
            }
            if (part.size() >= 2) out.push_back(Road{cls, name, std::move(part)});
        }
    }
    return out;
}

std::vector<std::vector<std::pair<double, double>>> ringsWithin(const std::string& shp, double qx0, double qy0, double qx1, double qy1,
                                                               double minArea, const std::atomic<bool>* cancel, std::string* err) {
    std::vector<std::vector<std::pair<double, double>>> out;
    const fs::path sp = fs::u8path(shp);
    fs::path pp = sp;
    pp.replace_extension(".prj");
    const std::string prj = readSmall(pp);
    const bool geographic = prj.empty() || prj.rfind("GEOGCS", 0) == 0;
    double bx0 = qx0, by0 = qy0, bx1 = qx1, by1 = qy1;
    if (geographic) {   // 네 모서리를 경위도로 — 그 상자
        bx0 = by0 = 1e300; bx1 = by1 = -1e300;
        for (double x : {qx0, qx1})
            for (double y : {qy0, qy1}) {
                double lon = 0, lat = 0;
                to4326(x, y, lon, lat);
                bx0 = std::min(bx0, lon); bx1 = std::max(bx1, lon); by0 = std::min(by0, lat); by1 = std::max(by1, lat);
            }
    }
    std::ifstream f(sp, std::ios::binary);
    if (!f) { if (err) *err = "면 .shp 를 못 엶"; return out; }
    std::vector<unsigned char> buf;
    std::size_t at = 0, have = 0;
    auto ensure = [&](std::size_t n) -> bool {
        if (have - at >= n) return true;
        const std::size_t keep = have - at;
        std::vector<unsigned char> nb(std::max<std::size_t>(n, 8u << 20) + keep);
        std::memcpy(nb.data(), buf.data() + at, keep);
        f.read(reinterpret_cast<char*>(nb.data() + keep), static_cast<std::streamsize>(nb.size() - keep));
        have = keep + static_cast<std::size_t>(f.gcount());
        buf.swap(nb);
        at = 0;
        return have >= n;
    };
    if (!ensure(100) || be32(buf.data()) != 9994) { if (err) *err = "면 .shp 머리가 이상함"; return out; }
    if (le32(buf.data() + 32) % 10 != 5) { if (err) *err = "면 자료가 아님"; return out; }
    at = 100;
    std::size_t seen = 0;
    while (ensure(8)) {
        const std::size_t len = static_cast<std::size_t>(be32(buf.data() + at + 4)) * 2;
        at += 8;
        if (!ensure(len)) break;
        const unsigned char* bb = buf.data() + at;
        at += len;
        if ((++seen & 0xFFFF) == 0 && cancel && cancel->load()) break;
        if (len < 44 || le32(bb) % 10 != 5) continue;
        const double x0 = ledbl(bb + 4), y0 = ledbl(bb + 12), x1 = ledbl(bb + 20), y1 = ledbl(bb + 28);
        if (x1 < bx0 || x0 > bx1 || y1 < by0 || y0 > by1) continue;
        const int np = le32(bb + 36), npt = le32(bb + 40);
        if (np <= 0 || npt < 3 || 44 + static_cast<std::size_t>(np) * 4 + static_cast<std::size_t>(npt) * 16 > len) continue;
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
            double a2 = 0;   // 넓이 × 2 — 시계 방향(음수) = 바깥 고리, 반시계 = 구멍
            for (std::size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++) a2 += ring[j].first * ring[i].second - ring[i].first * ring[j].second;
            if (a2 >= 0 || -a2 / 2 < minArea) continue;
            out.push_back(std::move(ring));
        }
    }
    return out;
}

std::vector<std::pair<double, double>> simplifyLine(const std::vector<std::pair<double, double>>& pts, double tol) {
    if (pts.size() < 3 || tol <= 0) return pts;
    std::vector<char> keep(pts.size(), 0);
    keep.front() = keep.back() = 1;
    std::vector<std::pair<std::size_t, std::size_t>> stack{{0, pts.size() - 1}};
    while (!stack.empty()) {
        const auto [a, b] = stack.back();
        stack.pop_back();
        double best = -1;
        std::size_t at = a;
        for (std::size_t i = a + 1; i < b; ++i) {
            const double d = segDist(pts[i].first, pts[i].second, pts[a].first, pts[a].second, pts[b].first, pts[b].second);
            if (d > best) { best = d; at = i; }
        }
        if (best > tol) {
            keep[at] = 1;
            stack.push_back({a, at});
            stack.push_back({at, b});
        }
    }
    std::vector<std::pair<double, double>> out;
    for (std::size_t i = 0; i < pts.size(); ++i)
        if (keep[i]) out.push_back(pts[i]);
    return out;
}

}  // namespace site
