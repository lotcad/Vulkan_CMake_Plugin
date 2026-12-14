#include "shp_search.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <unordered_set>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <map>
#include <string_view>

#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  define NOMINMAX
#  include <windows.h>
#else
#  include <iconv.h>
#endif

namespace site {

namespace fs = std::filesystem;

// ── 글자 ────────────────────────────────────────────────────────────────────
namespace {
#ifdef _WIN32
    std::string convert(const std::string& s, UINT from, UINT to) {
        if (s.empty()) return {};
        const int nw = MultiByteToWideChar(from, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
        if (nw <= 0) return {};
        std::wstring w(static_cast<size_t>(nw), L'\0');
        MultiByteToWideChar(from, 0, s.data(), static_cast<int>(s.size()), w.data(), nw);
        const int nb = WideCharToMultiByte(to, 0, w.data(), nw, nullptr, 0, nullptr, nullptr);
        if (nb <= 0) return {};
        std::string out(static_cast<size_t>(nb), '\0');
        WideCharToMultiByte(to, 0, w.data(), nw, out.data(), nb, nullptr, nullptr);
        return out;
    }
#else
    std::string convert(const std::string& s, const char* from, const char* to) {
        if (s.empty()) return {};
        iconv_t cd = iconv_open(to, from);
        if (cd == reinterpret_cast<iconv_t>(-1)) return {};
        std::string out(s.size() * 2 + 8, '\0');
        char* in = const_cast<char*>(s.data());
        size_t inLeft = s.size();
        char* o = out.data();
        size_t oLeft = out.size();
        while (inLeft > 0) {
            if (iconv(cd, &in, &inLeft, &o, &oLeft) != static_cast<size_t>(-1)) break;
            if (errno == E2BIG) {   // 칸 늘리기
                const size_t used = static_cast<size_t>(o - out.data());
                out.resize(out.size() * 2);
                o = out.data() + used;
                oLeft = out.size() - used;
            } else {                // 못 바꾸는 바이트 — 건너뛴다
                ++in; --inLeft;
            }
        }
        out.resize(static_cast<size_t>(o - out.data()));
        iconv_close(cd);
        return out;
    }
#endif

    std::string_view trim(std::string_view v) {
        while (!v.empty() && (v.front() == ' ' || v.front() == '\0')) v.remove_prefix(1);
        while (!v.empty() && (v.back() == ' ' || v.back() == '\0')) v.remove_suffix(1);
        return v;
    }

    bool isJibun(const std::string& t) {   // 123 · 123-4
        if (t.empty() || !std::isdigit(static_cast<unsigned char>(t.front())) || !std::isdigit(static_cast<unsigned char>(t.back())))
            return false;
        int dash = 0;
        for (char c : t) {
            if (c == '-') { if (++dash > 1) return false; }
            else if (!std::isdigit(static_cast<unsigned char>(c))) return false;
        }
        return true;
    }

    bool startsWith(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
    bool endsWith(const std::string& s, const char* p) {
        const size_t n = std::strlen(p);
        return s.size() >= n && s.compare(s.size() - n, n, p) == 0;
    }
}  // namespace

#ifdef _WIN32
std::string utf8ToCp949(const std::string& s) { return convert(s, CP_UTF8, 949); }
std::string cp949ToUtf8(const std::string& s) { return convert(s, 949, CP_UTF8); }
#else
std::string utf8ToCp949(const std::string& s) { return convert(s, "UTF-8", "CP949"); }
std::string cp949ToUtf8(const std::string& s) { return convert(s, "CP949", "UTF-8"); }
#endif

// ── 묻는 말 ──────────────────────────────────────────────────────────────────
namespace {
    bool allDigits(const std::string& t) {
        return !t.empty() && std::all_of(t.begin(), t.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
    }
    void replaceAll(std::string& s, const std::string& a, const std::string& b) {
        for (std::size_t p = s.find(a); p != std::string::npos; p = s.find(a, p + b.size())) s.replace(p, a.size(), b);
    }

    // 낱말 하나가 층이면 q 에 담고 true — "3층" "3/20층" "3층/20층" "지하1층" "B1" "B1층" "3F" "중/15층" "고층"
    bool parseFloorToken(const std::string& tok, AddressQuery& q) {
        static const std::string kFloor = "\xEC\xB8\xB5";             // 층
        static const std::string kUnder = "\xEC\xA7\x80\xED\x95\x98"; // 지하
        static const char* kLevels[] = {"\xEC\xA0\x80", "\xEC\xA4\x91", "\xEA\xB3\xA0"};   // 저 · 중 · 고
        std::string t = tok;
        const bool hasFloor = t.find(kFloor) != std::string::npos;
        replaceAll(t, kFloor, "");
        bool upperF = false;
        if (!hasFloor && t.size() >= 2 && (t.back() == 'F' || t.back() == 'f') && allDigits(t.substr(0, t.size() - 1))) { t.pop_back(); upperF = true; }
        bool basement = false;
        if (t.rfind(kUnder, 0) == 0) { t = t.substr(kUnder.size()); basement = true; }
        else if (!t.empty() && (t[0] == 'B' || t[0] == 'b') && allDigits(t.substr(1))) { t = t.substr(1); basement = true; }
        std::string a = t, b;
        const auto slash = t.find('/');
        if (slash != std::string::npos) { a = t.substr(0, slash); b = t.substr(slash + 1); }
        if (!b.empty() && !allDigits(b)) return false;
        std::string level;
        for (const char* l : kLevels) if (a == l) level = l;
        if (level.empty() && !allDigits(a)) return false;
        // 층 표시 없이 숫자만이면(3/20 · B1 · 3F 말고는) 지번일 수 있다
        if (!hasFloor && !upperF && !basement && slash == std::string::npos) return false;
        if (!hasFloor && level.empty() && slash != std::string::npos && b.empty()) return false;
        q.floorWord = level;
        q.floor = level.empty() ? std::atoi(a.c_str()) : 0;
        q.basement = basement;
        q.totalFloors = b.empty() ? 0 : std::atoi(b.c_str());
        return q.floor > 0 || !level.empty();
    }
}  // namespace

AddressQuery parseAddressQuery(const std::string& utf8) {
    AddressQuery q;
    std::string s = utf8;
    for (char& c : s) if (c == ',' || c == '\t') c = ' ';
    // "3 층" → "3층", "지하 1층" → "지하1층", "3 / 20층" → "3/20층"
    replaceAll(s, " \xEC\xB8\xB5", "\xEC\xB8\xB5");
    replaceAll(s, "\xEC\xA7\x80\xED\x95\x98 ", "\xEC\xA7\x80\xED\x95\x98");
    replaceAll(s, " / ", "/");
    std::vector<std::string> tok;
    {
        std::string t;
        for (char c : s) {
            if (c == ' ') { if (!t.empty()) tok.push_back(t), t.clear(); }
            else t += c;
        }
        if (!t.empty()) tok.push_back(t);
    }
    static const char* kSan = "\xEC\x82\xB0";           // 산
    static const char* kBeonji = "\xEB\xB2\x88\xEC\xA7\x80";   // 번지
    bool afterFloor = false;
    for (std::string t : tok) {
        if (afterFloor) { q.concept += (q.concept.empty() ? "" : " ") + t; continue; }
        if (q.floor == 0 && q.floorWord.empty() && parseFloorToken(t, q)) {
            afterFloor = !q.names.empty() || !q.jibun.empty();   // "3층 역삼동 737" 처럼 층이 앞이면 뒤는 주소
            continue;
        }
        if (t == kSan) { q.san = true; continue; }
        if (endsWith(t, kBeonji)) t.resize(t.size() - std::strlen(kBeonji));
        std::string num = t;
        bool san = false;
        if (startsWith(num, kSan)) { num = num.substr(std::strlen(kSan)); san = true; }
        if (q.jibun.empty() && isJibun(num)) {
            q.jibun = num;
            if (san) q.san = true;
            continue;
        }
        if (!t.empty()) q.names.push_back(t);
    }
    return q;
}

// ── 파일 찾기 ────────────────────────────────────────────────────────────────
std::vector<ShpFile> findShpFiles(const std::vector<std::string>& folders) {
    std::vector<ShpFile> out;
    auto sibling = [](const fs::path& shp, const char* ext) -> std::string {
        std::error_code ec;
        for (const char* e : {ext}) {
            fs::path p = shp;
            p.replace_extension(e);
            if (fs::exists(p, ec)) return p.u8string();
            std::string up = e;
            for (char& c : up) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            p.replace_extension(up);
            if (fs::exists(p, ec)) return p.u8string();
        }
        return {};
    };
    for (const auto& folder : folders) {
        std::error_code ec;
        const fs::path root = fs::u8path(folder);
        if (!fs::is_directory(root, ec)) continue;
        for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
            if (ec) break;
            if (it.depth() > 1) { it.disable_recursion_pending(); continue; }
            if (it->is_directory(ec)) {   // 푸는 중인 자료(regions.cpp — …part)는 건너뛴다
                const std::string n = it->path().filename().u8string();
                if (n.size() > 5 && n.compare(n.size() - 5, 5, ".part") == 0) it.disable_recursion_pending();
                continue;
            }
            if (!it->is_regular_file(ec)) continue;
            std::string ext = it->path().extension().u8string();
            for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext != ".shp") continue;
            if (it->path().filename().u8string().rfind("gis_osm_", 0) == 0) continue;   // 오픈스트리트맵(도로 등 — roads.cpp)은 건물 자료가 아니다
            ShpFile f;
            f.shp = it->path().u8string();
            f.dbf = sibling(it->path(), ".dbf");
            f.shx = sibling(it->path(), ".shx");
            if (!f.dbf.empty() && !f.shx.empty()) out.push_back(std::move(f));
        }
    }
    std::sort(out.begin(), out.end(), [](const ShpFile& a, const ShpFile& b) { return a.shp < b.shp; });
    return out;
}

// ── .dbf 훑기 ────────────────────────────────────────────────────────────────
namespace {
    struct Field { std::string name; size_t off = 0, len = 0; };

    struct DbfLayout {
        uint32_t count = 0;
        size_t headerLen = 0, recordLen = 0;
        std::map<std::string, Field> fields;
        const Field* get(const char* n) const {
            auto it = fields.find(n);
            return it == fields.end() ? nullptr : &it->second;
        }
    };

    bool readLayout(std::ifstream& in, DbfLayout& L, std::string& err) {
        unsigned char h[32];
        if (!in.read(reinterpret_cast<char*>(h), 32)) { err = "dbf 머리를 못 읽음"; return false; }
        L.count = h[4] | (h[5] << 8) | (h[6] << 16) | (static_cast<uint32_t>(h[7]) << 24);
        L.headerLen = h[8] | (h[9] << 8);
        L.recordLen = h[10] | (h[11] << 8);
        if (L.headerLen < 33 || L.recordLen < 2) { err = "dbf 머리가 이상함"; return false; }
        std::vector<unsigned char> d(L.headerLen - 32);
        if (!in.read(reinterpret_cast<char*>(d.data()), static_cast<std::streamsize>(d.size()))) { err = "dbf 칸 정의를 못 읽음"; return false; }
        size_t off = 1;   // 0 = 지움 표시
        for (size_t k = 0; k + 32 <= d.size() && d[k] != 0x0D; k += 32) {
            Field f;
            f.name.assign(reinterpret_cast<const char*>(&d[k]), strnlen(reinterpret_cast<const char*>(&d[k]), 11));
            f.len = d[k + 16];
            f.off = off;
            off += f.len;
            L.fields[f.name] = f;
        }
        if (off > L.recordLen) { err = "dbf 칸 폭이 레코드보다 김"; return false; }
        return true;
    }

    std::string_view fieldOf(const char* rec, const Field* f) {
        return f ? trim(std::string_view(rec + f->off, f->len)) : std::string_view();
    }
}  // namespace

std::string firstRecordField(const ShpFile& file, const char* field) {
    std::ifstream in(fs::u8path(file.dbf), std::ios::binary);
    if (!in) return {};
    DbfLayout L;
    std::string err;
    if (!readLayout(in, L, err) || L.count == 0) return {};
    const Field* f = L.get(field);
    if (!f) return {};
    std::vector<char> rec(L.recordLen);
    in.seekg(static_cast<std::streamoff>(L.headerLen));
    for (uint32_t i = 0; i < std::min<uint32_t>(L.count, 50); ++i) {   // 지운 레코드는 건너뛴다
        if (!in.read(rec.data(), static_cast<std::streamsize>(rec.size()))) return {};
        if (rec[0] == '*') continue;
        return cp949ToUtf8(std::string(fieldOf(rec.data(), f)));
    }
    return {};
}

SearchResult searchBuildings(const std::vector<ShpFile>& files, const AddressQuery& q,
                             std::size_t maxHits, const std::atomic<bool>* cancel) {
    SearchResult res;
    const auto t0 = std::chrono::steady_clock::now();
    if (q.names.empty() && q.jibun.empty()) { res.error = "찾을 말이 없습니다"; return res; }

    std::vector<std::string> names;   // CP949 바이트
    for (const auto& n : q.names) {
        std::string c = utf8ToCp949(n);
        if (c.empty()) { res.error = "CP949 로 못 바꾸는 글자: " + n; return res; }
        names.push_back(std::move(c));
    }

    for (size_t fi = 0; fi < files.size() && !res.truncated; ++fi) {
        std::ifstream in(fs::u8path(files[fi].dbf), std::ios::binary);
        if (!in) { res.error = "못 엶: " + files[fi].dbf; continue; }
        DbfLayout L;
        std::string err;
        if (!readLayout(in, L, err)) { res.error = files[fi].dbf + ": " + err; continue; }
        const Field *fPnu = L.get("A2"), *fDong = L.get("A4"), *fJibun = L.get("A5"), *fSan = L.get("A6"),
                    *fUse = L.get("A9"), *fName = L.get("A24"), *fBlock = L.get("A25"), *fFloors = L.get("A26");
        if (!fDong || !fJibun) { res.error = files[fi].dbf + ": 건물통합정보 칸(A4·A5)이 없음"; continue; }

        in.seekg(static_cast<std::streamoff>(L.headerLen));
        const size_t perChunk = std::max<size_t>(1, (16u << 20) / L.recordLen);
        std::vector<char> buf(perChunk * L.recordLen);
        uint32_t rec = 0;
        while (rec < L.count) {
            if (cancel && cancel->load(std::memory_order_relaxed)) { res.error = "취소됨"; break; }
            const size_t want = std::min<size_t>(perChunk, L.count - rec);
            in.read(buf.data(), static_cast<std::streamsize>(want * L.recordLen));
            const size_t got = static_cast<size_t>(in.gcount()) / L.recordLen;
            if (got == 0) break;
            for (size_t k = 0; k < got; ++k, ++rec) {
                const char* r = buf.data() + k * L.recordLen;
                if (r[0] == '*') continue;   // 지운 레코드
                if (!q.jibun.empty()) {
                    if (fieldOf(r, fJibun) != q.jibun) continue;
                    const bool san = fieldOf(r, fSan) == "2";
                    if (san != q.san) continue;
                    const std::string_view dong = fieldOf(r, fDong);
                    bool ok = true;
                    for (const auto& n : names) if (dong.find(n) == std::string_view::npos) { ok = false; break; }
                    if (!ok) continue;
                } else {
                    const std::string_view a = fieldOf(r, fDong), b = fieldOf(r, fName), c = fieldOf(r, fBlock);
                    bool ok = true;
                    for (const auto& n : names)
                        if (a.find(n) == std::string_view::npos && b.find(n) == std::string_view::npos &&
                            c.find(n) == std::string_view::npos) { ok = false; break; }
                    if (!ok) continue;
                }
                BuildingHit h;
                h.file = fi;
                h.record = rec;
                auto u = [&](const Field* f) { return cp949ToUtf8(std::string(fieldOf(r, f))); };
                h.pnu = std::string(fieldOf(r, fPnu));
                h.dong = u(fDong);
                h.jibun = std::string(fieldOf(r, fJibun));
                if (fieldOf(r, fSan) == "2") h.jibun = "\xEC\x82\xB0" + h.jibun;   // 산
                h.name = u(fName);
                h.block = u(fBlock);
                h.usage = u(fUse);
                h.floors = std::string(fieldOf(r, fFloors));
                // CP949 바이트 비교는 두 글자에 걸친 우연한 일치가 날 수 있다 — UTF-8 로 다시 본다
                bool ok = true;
                for (const auto& n : q.names) {
                    const bool in = h.dong.find(n) != std::string::npos ||
                                    (q.jibun.empty() && (h.name.find(n) != std::string::npos || h.block.find(n) != std::string::npos));
                    if (!in) { ok = false; break; }
                }
                if (!ok) continue;
                res.hits.push_back(std::move(h));
                if (res.hits.size() >= maxHits) { res.truncated = true; break; }
            }
            if (res.truncated) break;
        }
    }
    res.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return res;
}

// ── .shx → .shp 상자 ─────────────────────────────────────────────────────────
bool fillBounds(const std::vector<ShpFile>& files, std::vector<BuildingHit>& hits, std::string* err) {
    std::map<size_t, std::vector<BuildingHit*>> byFile;
    for (auto& h : hits) byFile[h.file].push_back(&h);
    bool all = true;
    for (auto& [fi, list] : byFile) {
        std::ifstream shx(fs::u8path(files[fi].shx), std::ios::binary), shp(fs::u8path(files[fi].shp), std::ios::binary);
        if (!shx || !shp) { if (err) *err = "못 엶: " + files[fi].shp; all = false; continue; }
        for (BuildingHit* h : list) {
            unsigned char e[8];
            shx.seekg(100 + 8 * static_cast<std::streamoff>(h->record));
            if (!shx.read(reinterpret_cast<char*>(e), 8)) { all = false; continue; }
            const uint64_t words = (static_cast<uint32_t>(e[0]) << 24) | (e[1] << 16) | (e[2] << 8) | e[3];
            shp.seekg(static_cast<std::streamoff>(words * 2 + 8));
            int32_t type = 0;
            double box[4];
            if (!shp.read(reinterpret_cast<char*>(&type), 4) || type == 0 ||
                !shp.read(reinterpret_cast<char*>(box), sizeof box)) { all = false; continue; }   // 둘 다 리틀 엔디언(맥·윈도·x86 리눅스)
            h->minX = box[0]; h->minY = box[1]; h->maxX = box[2]; h->maxY = box[3];
        }
    }
    return all;
}

// ── 반경 안 건물 ─────────────────────────────────────────────────────────────
namespace {
    // .dbf 를 훑어 A1 이 맞는 레코드(파일 · 레코드 번호). 취소면 false
    bool recordsOfA1(const std::vector<ShpFile>& files, const std::vector<std::string>& a1s, std::vector<BuildingHit>& hits,
                     const std::atomic<bool>* cancel, std::string* err);
}

bool locateBuildings(const std::vector<ShpFile>& files, const std::vector<std::string>& a1s,
                     double box[4], const std::atomic<bool>* cancel, std::string* err) {
    std::vector<BuildingHit> hits;
    if (!recordsOfA1(files, a1s, hits, cancel, err)) return false;
    if (hits.empty()) { if (err) *err = "고른 건물을 자료 파일에서 못 찾았습니다(다른 날짜의 자료?)"; return false; }
    fillBounds(files, hits, err);
    box[0] = box[1] = 1e300;
    box[2] = box[3] = -1e300;
    for (const auto& h : hits) {
        if (h.maxX < h.minX) continue;
        box[0] = std::min(box[0], h.minX); box[1] = std::min(box[1], h.minY);
        box[2] = std::max(box[2], h.maxX); box[3] = std::max(box[3], h.maxY);
    }
    return box[2] >= box[0];
}

bool readBuildingShape(const std::vector<ShpFile>& files, const std::string& a1, BuildingShape& out,
                       const std::atomic<bool>* cancel, std::string* err) {
    std::vector<BuildingHit> hits;
    if (!recordsOfA1(files, {a1}, hits, cancel, err)) return false;
    if (hits.empty()) { if (err) *err = "그 건물(A1 " + a1 + ")을 자료 파일에서 못 찾았습니다"; return false; }
    const BuildingHit& h = hits.front();
    std::ifstream shx(fs::u8path(files[h.file].shx), std::ios::binary), shp(fs::u8path(files[h.file].shp), std::ios::binary);
    if (!shx || !shp) { if (err) *err = "못 엶: " + files[h.file].shp; return false; }
    unsigned char e[8];
    shx.seekg(100 + 8 * static_cast<std::streamoff>(h.record));
    if (!shx.read(reinterpret_cast<char*>(e), 8)) { if (err) *err = ".shx 가 짧습니다"; return false; }
    const uint64_t words = (static_cast<uint32_t>(e[0]) << 24) | (e[1] << 16) | (e[2] << 8) | e[3];
    shp.seekg(static_cast<std::streamoff>(words * 2 + 8));
    int32_t type = 0, nParts = 0, nPoints = 0;
    double box[4];
    if (!shp.read(reinterpret_cast<char*>(&type), 4) || (type != 5 && type != 15 && type != 25) ||   // 다각형(·Z·M)
        !shp.read(reinterpret_cast<char*>(box), sizeof box) || !shp.read(reinterpret_cast<char*>(&nParts), 4) ||
        !shp.read(reinterpret_cast<char*>(&nPoints), 4) || nParts <= 0 || nPoints <= 0 || nParts > 10000 || nPoints > 1000000) {
        if (err) *err = "다각형이 아닌 레코드입니다(형 " + std::to_string(type) + ")";
        return false;
    }
    std::vector<int32_t> parts(static_cast<size_t>(nParts));
    std::vector<double> xy(static_cast<size_t>(nPoints) * 2);
    if (!shp.read(reinterpret_cast<char*>(parts.data()), static_cast<std::streamsize>(parts.size() * 4)) ||
        !shp.read(reinterpret_cast<char*>(xy.data()), static_cast<std::streamsize>(xy.size() * 8))) {
        if (err) *err = ".shp 레코드가 짧습니다";
        return false;
    }
    out = BuildingShape{};
    out.box[0] = box[0]; out.box[1] = box[1]; out.box[2] = box[2]; out.box[3] = box[3];
    for (int32_t p = 0; p < nParts; ++p) {
        const int32_t b = parts[static_cast<size_t>(p)], en = p + 1 < nParts ? parts[static_cast<size_t>(p) + 1] : nPoints;
        if (b < 0 || en > nPoints || en - b < 3) continue;
        std::vector<std::pair<double, double>> ring;
        for (int32_t k = b; k < en; ++k) ring.emplace_back(xy[2 * static_cast<size_t>(k)], xy[2 * static_cast<size_t>(k) + 1]);
        if (ring.size() > 3 && ring.front() == ring.back()) ring.pop_back();   // 닫는 점은 뺀다
        out.rings.push_back(std::move(ring));
    }
    if (out.rings.empty()) { if (err) *err = "윤곽 점이 없습니다"; return false; }
    return true;
}

namespace {
bool recordsOfA1(const std::vector<ShpFile>& files, const std::vector<std::string>& a1s, std::vector<BuildingHit>& hits,
                 const std::atomic<bool>* cancel, std::string* err) {
    std::unordered_set<std::string> want(a1s.begin(), a1s.end());
    for (size_t fi = 0; fi < files.size() && hits.size() < want.size(); ++fi) {
        std::ifstream in(fs::u8path(files[fi].dbf), std::ios::binary);
        DbfLayout L;
        std::string e;
        if (!in || !readLayout(in, L, e)) continue;
        const Field* fId = L.get("A1");
        if (!fId) continue;
        in.seekg(static_cast<std::streamoff>(L.headerLen));
        const size_t perChunk = std::max<size_t>(1, (16u << 20) / L.recordLen);
        std::vector<char> buf(perChunk * L.recordLen);
        for (uint32_t rec = 0; rec < L.count;) {
            if (cancel && cancel->load(std::memory_order_relaxed)) { if (err) *err = "취소됨"; return false; }
            const size_t want_n = std::min<size_t>(perChunk, L.count - rec);
            in.read(buf.data(), static_cast<std::streamsize>(want_n * L.recordLen));
            const size_t got = static_cast<size_t>(in.gcount()) / L.recordLen;
            if (got == 0) break;
            for (size_t k = 0; k < got; ++k, ++rec) {
                const char* r = buf.data() + k * L.recordLen;
                if (r[0] == '*') continue;
                if (want.count(std::string(fieldOf(r, fId)))) {
                    BuildingHit h;
                    h.file = fi;
                    h.record = rec;
                    hits.push_back(h);
                }
            }
        }
    }
    return true;
}
}  // namespace

bool isResidentialUsage(const std::string& u) { return u == "공동주택" || u == "단독주택"; }

std::map<std::string, double> residentialAreaByDong(const std::vector<ShpFile>& files, const std::set<std::string>& codes,
                                                    const std::atomic<bool>* cancel, std::string* err) {
    static std::mutex mu;
    static std::map<std::string, std::map<std::string, double>> memo;   // .dbf 경로 → 동 코드 → 연면적(훑은 동만)
    static std::map<std::string, std::set<std::string>> scanned;        // .dbf 경로 → 훑은 동 코드
    const std::string apt = utf8ToCp949("공동주택"), house = utf8ToCp949("단독주택");
    std::map<std::string, double> out;
    for (const auto& file : files) {
        std::set<std::string> need;
        {
            std::lock_guard<std::mutex> lk(mu);
            for (const auto& c : codes) if (!scanned[file.dbf].count(c)) need.insert(c);
        }
        if (!need.empty()) {
            std::ifstream in(fs::u8path(file.dbf), std::ios::binary);
            DbfLayout L;
            std::string e;
            if (!in || !readLayout(in, L, e)) { if (err) *err = file.dbf + ": " + (e.empty() ? "못 엶" : e); continue; }
            const Field *fPnu = L.get("A2"), *fUse = L.get("A9"), *fArea = L.get("A14");
            if (!fPnu || !fUse || !fArea) { if (err) *err = file.dbf + ": A2·A9·A14 칸 없음"; continue; }
            std::map<std::string, double> got;
            const size_t chunkRecs = std::max<size_t>(1, (16u << 20) / L.recordLen);
            std::vector<char> buf(chunkRecs * L.recordLen);
            bool cancelled = false;
            for (uint32_t done = 0; done < L.count;) {
                if (cancel && cancel->load(std::memory_order_relaxed)) { cancelled = true; break; }
                const size_t n = std::min<size_t>(chunkRecs, L.count - done);
                if (!in.read(buf.data(), static_cast<std::streamsize>(n * L.recordLen))) break;
                for (size_t k = 0; k < n; ++k) {
                    const char* r = buf.data() + k * L.recordLen;
                    if (r[0] == '*') continue;
                    const std::string_view use = fieldOf(r, fUse);
                    if (use != apt && use != house) continue;
                    const std::string_view pnu = fieldOf(r, fPnu);
                    if (pnu.size() < 10) continue;
                    const std::string code(pnu.substr(0, 10));
                    if (!need.count(code)) continue;
                    got[code] += std::atof(std::string(fieldOf(r, fArea)).c_str());
                }
                done += static_cast<uint32_t>(n);
            }
            if (cancelled) { if (err) *err = "취소됨"; return out; }
            std::lock_guard<std::mutex> lk(mu);
            for (const auto& c : need) { scanned[file.dbf].insert(c); memo[file.dbf][c] = got.count(c) ? got[c] : 0.0; }
        }
        std::lock_guard<std::mutex> lk(mu);
        for (const auto& c : codes) {
            const auto& m = memo[file.dbf];
            if (const auto it = m.find(c); it != m.end()) out[c] += it->second;
        }
    }
    return out;
}

long long countWithin(const ShpFile& file, double cx, double cy, double r, const std::atomic<bool>* cancel) {
    std::ifstream shp(fs::u8path(file.shp), std::ios::binary);
    if (!shp) return -1;
    double fileBox[4];
    shp.seekg(36);
    if (!shp.read(reinterpret_cast<char*>(fileBox), sizeof fileBox)) return -1;
    const double r2 = r * r;
    const double nx = std::clamp(cx, fileBox[0], fileBox[2]), ny = std::clamp(cy, fileBox[1], fileBox[3]);
    if ((nx - cx) * (nx - cx) + (ny - cy) * (ny - cy) > r2) return 0;
    shp.seekg(100);
    std::vector<char> buf;
    size_t pos = 0;
    bool eof = false;
    auto need = [&](size_t n) {
        if (buf.size() - pos >= n) return true;
        if (eof) return false;
        buf.erase(buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(pos));
        pos = 0;
        const size_t keep = buf.size(), chunk = std::max<size_t>(n, 16u << 20);
        buf.resize(keep + chunk);
        shp.read(buf.data() + keep, static_cast<std::streamsize>(chunk));
        const size_t got = static_cast<size_t>(shp.gcount());
        buf.resize(keep + got);
        if (got < chunk) eof = true;
        return buf.size() >= n;
    };
    long long n = 0;
    for (uint32_t rec = 0; need(8); ++rec) {
        if ((rec & 0xFFFF) == 0 && cancel && cancel->load(std::memory_order_relaxed)) return -1;
        const unsigned char* h = reinterpret_cast<const unsigned char*>(buf.data() + pos);
        const size_t len = static_cast<size_t>((static_cast<uint32_t>(h[4]) << 24) | (h[5] << 16) | (h[6] << 8) | h[7]) * 2;
        if (!need(8 + len)) break;
        const char* c = buf.data() + pos + 8;
        pos += 8 + len;
        int32_t type = 0;
        if (len >= 4) std::memcpy(&type, c, 4);
        if (type == 0 || len < 36) continue;
        double b[4];
        std::memcpy(b, c + 4, sizeof b);
        const double mx = 0.5 * (b[0] + b[2]), my = 0.5 * (b[1] + b[3]);
        if ((mx - cx) * (mx - cx) + (my - cy) * (my - cy) <= r2) ++n;
    }
    return n;
}

std::vector<Building> buildingsWithin(const std::vector<ShpFile>& files, double cx, double cy, double r,
                                      const std::atomic<bool>* cancel, std::string* err, bool withShape) {
    std::vector<Building> out;
    const double r2 = r * r;
    for (size_t fi = 0; fi < files.size(); ++fi) {
        // 1) .shp 를 큰 덩어리로 차례로 읽으며 레코드 머리 + 상자만 본다
        //    (레코드마다 seekg 로 건너뛰면 스트림 버퍼가 매번 비워져 300만 동에 1분이 넘었다)
        std::ifstream shp(fs::u8path(files[fi].shp), std::ios::binary);
        if (!shp) { if (err) *err = "못 엶: " + files[fi].shp; continue; }
        double fileBox[4];
        shp.seekg(36);
        if (!shp.read(reinterpret_cast<char*>(fileBox), sizeof fileBox)) continue;
        // 파일 상자가 원과 안 겹치면 통째로 건너뛴다
        const double nx = std::clamp(cx, fileBox[0], fileBox[2]), ny = std::clamp(cy, fileBox[1], fileBox[3]);
        if ((nx - cx) * (nx - cx) + (ny - cy) * (ny - cy) > r2) continue;
        shp.seekg(100);
        std::vector<std::pair<uint32_t, std::pair<double, double>>> inside;   // 레코드 · 가운데
        std::vector<std::vector<std::vector<std::pair<double, double>>>> shapes;   // withShape — inside 와 나란히
        std::vector<char> buf;
        size_t pos = 0;
        bool eof = false;
        auto need = [&](size_t n) {   // buf[pos..] 에 n 바이트가 있게(모자라면 더 읽는다)
            if (buf.size() - pos >= n) return true;
            if (eof) return false;
            buf.erase(buf.begin(), buf.begin() + static_cast<std::ptrdiff_t>(pos));
            pos = 0;
            const size_t keep = buf.size(), chunk = std::max<size_t>(n, 16u << 20);
            buf.resize(keep + chunk);
            shp.read(buf.data() + keep, static_cast<std::streamsize>(chunk));
            const size_t got = static_cast<size_t>(shp.gcount());
            buf.resize(keep + got);
            if (got < chunk) eof = true;
            return buf.size() >= n;
        };
        for (uint32_t rec = 0; need(8); ++rec) {
            if ((rec & 0xFFFF) == 0 && cancel && cancel->load(std::memory_order_relaxed)) { if (err) *err = "취소됨"; return out; }
            const unsigned char* h = reinterpret_cast<const unsigned char*>(buf.data() + pos);
            const size_t len = static_cast<size_t>((static_cast<uint32_t>(h[4]) << 24) | (h[5] << 16) | (h[6] << 8) | h[7]) * 2;
            if (!need(8 + len)) break;
            const char* c = buf.data() + pos + 8;
            pos += 8 + len;
            int32_t type = 0;
            if (len >= 4) std::memcpy(&type, c, 4);
            if (type == 0 || len < 36) continue;
            double b[4];
            std::memcpy(b, c + 4, sizeof b);   // 리틀 엔디언
            const double mx = 0.5 * (b[0] + b[2]), my = 0.5 * (b[1] + b[3]);
            if ((mx - cx) * (mx - cx) + (my - cy) * (my - cy) > r2) continue;
            inside.push_back({rec, {mx, my}});
            if (!withShape) continue;
            auto& rings = shapes.emplace_back();
            if (type % 10 != 5 || len < 44) continue;
            int32_t np = 0, npt = 0;
            std::memcpy(&np, c + 36, 4);
            std::memcpy(&npt, c + 40, 4);
            if (np <= 0 || npt < 3 || 44 + static_cast<size_t>(np) * 4 + static_cast<size_t>(npt) * 16 > len) continue;
            for (int32_t k = 0; k < np; ++k) {
                int32_t s0 = 0, s1 = npt;
                std::memcpy(&s0, c + 44 + k * 4, 4);
                if (k + 1 < np) std::memcpy(&s1, c + 44 + (k + 1) * 4, 4);
                auto& ring = rings.emplace_back();
                for (int32_t q = std::max(0, s0); q < s1 && q < npt; ++q) {
                    double xy[2];
                    std::memcpy(xy, c + 44 + static_cast<size_t>(np) * 4 + static_cast<size_t>(q) * 16, 16);
                    ring.push_back({xy[0], xy[1]});
                }
                if (ring.size() > 1 && ring.front() == ring.back()) ring.pop_back();
                if (ring.size() < 3) rings.pop_back();
            }
        }
        if (inside.empty()) continue;
        // 2) 그 레코드만 .dbf 에서
        std::ifstream in(fs::u8path(files[fi].dbf), std::ios::binary);
        DbfLayout L;
        std::string e;
        if (!in || !readLayout(in, L, e)) { if (err) *err = files[fi].dbf + ": " + e; continue; }
        const Field *fId = L.get("A1"), *fPnu = L.get("A2"), *fDong = L.get("A4"), *fJibun = L.get("A5"), *fSan = L.get("A6"),
                    *fUse = L.get("A9"), *fFoot = L.get("A12"), *fArea = L.get("A14"), *fName = L.get("A24"),
                    *fBlock = L.get("A25"), *fFloors = L.get("A26"), *fHeight = L.get("A16");
        std::vector<char> rbuf(L.recordLen);
        for (size_t ii = 0; ii < inside.size(); ++ii) {
            const auto& [rec, c] = inside[ii];
            if (rec >= L.count) continue;
            in.seekg(static_cast<std::streamoff>(L.headerLen) + static_cast<std::streamoff>(rec) * static_cast<std::streamoff>(L.recordLen));
            if (!in.read(rbuf.data(), static_cast<std::streamsize>(L.recordLen))) break;
            const char* rr = rbuf.data();
            if (rr[0] == '*') continue;
            auto u = [&](const Field* f) { return cp949ToUtf8(std::string(fieldOf(rr, f))); };
            auto num = [&](const Field* f) { return std::atof(std::string(fieldOf(rr, f)).c_str()); };
            Building b;
            b.a1 = std::string(fieldOf(rr, fId));
            b.pnu = std::string(fieldOf(rr, fPnu));
            b.dong = u(fDong);
            b.jibun = std::string(fieldOf(rr, fJibun));
            if (fieldOf(rr, fSan) == "2") b.jibun = "\xEC\x82\xB0" + b.jibun;   // 산
            b.usage = u(fUse);
            b.name = u(fName);
            b.block = u(fBlock);
            b.area = num(fArea);
            b.footprint = num(fFoot);
            b.floors = static_cast<int>(num(fFloors));
            b.cx = c.first;
            b.cy = c.second;
            b.dist = std::hypot(c.first - cx, c.second - cy);
            if (fHeight) b.height = num(fHeight);
            if (withShape && ii < shapes.size()) b.rings = std::move(shapes[ii]);
            out.push_back(std::move(b));
        }
    }
    return out;
}

std::vector<Parcel> groupByParcel(const std::vector<BuildingHit>& hits) {
    std::vector<Parcel> out;
    std::map<std::pair<size_t, std::string>, size_t> at;
    for (size_t i = 0; i < hits.size(); ++i) {
        const auto key = std::make_pair(hits[i].file, hits[i].pnu);
        auto it = at.find(key);
        if (it == at.end()) {
            it = at.emplace(key, out.size()).first;
            Parcel p;
            p.file = hits[i].file;
            p.pnu = hits[i].pnu;
            p.dong = hits[i].dong;
            p.jibun = hits[i].jibun;
            out.push_back(std::move(p));
        }
        out[it->second].hits.push_back(i);
    }
    return out;
}

}  // namespace site
