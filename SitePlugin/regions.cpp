#include "regions.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

#ifdef _WIN32
#include <cstdio>
#else
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif

namespace fs = std::filesystem;

namespace site {

const std::vector<Sido>& sidos() {
    static const std::vector<Sido> t = {
        {"11", "서울특별시", "서울"},       {"26", "부산광역시", "부산"},       {"27", "대구광역시", "대구"},
        {"28", "인천광역시", "인천"},       {"29", "광주광역시", "광주"},       {"30", "대전광역시", "대전"},
        {"31", "울산광역시", "울산"},       {"36", "세종특별자치시", "세종"},   {"41", "경기도", "경기"},
        {"43", "충청북도", "충북"},         {"44", "충청남도", "충남"},         {"46", "전라남도", "전남"},
        {"47", "경상북도", "경북"},         {"48", "경상남도", "경남"},         {"50", "제주특별자치도", "제주"},
        {"51", "강원특별자치도", "강원"},   {"52", "전북특별자치도", "전북"},
    };
    return t;
}

std::string normalizeSidoCode(const std::string& code) {
    if (code == "42") return "51";
    if (code == "45") return "52";
    return code;
}

std::string sidoShort(const std::string& code) {
    const std::string c = normalizeSidoCode(code);
    for (const auto& s : sidos()) if (c == s.code) return s.shortName;
    return code.empty() ? std::string("시도 모름") : code;
}

std::string sidoFull(const std::string& code) {
    const std::string c = normalizeSidoCode(code);
    for (const auto& s : sidos()) if (c == s.code) return s.full;
    return code;
}

namespace {
    // 시도 이름의 다른 꼴(옛 이름 · "~시" · "~도")
    const std::map<std::string, std::string>& sidoAliases() {
        static const std::map<std::string, std::string> m = [] {
            std::map<std::string, std::string> a;
            for (const auto& s : sidos()) { a[s.full] = s.code; a[s.shortName] = s.code; }
            const char* extra[][2] = {
                {"서울시", "11"}, {"부산시", "26"}, {"대구시", "27"}, {"인천시", "28"}, {"광주광역시", "29"},
                {"대전시", "30"}, {"울산시", "31"}, {"세종시", "36"}, {"경기", "41"},
                {"충북도", "43"}, {"충남도", "44"}, {"전남도", "46"}, {"경북도", "47"}, {"경남도", "48"},
                {"제주도", "50"}, {"강원도", "51"}, {"전라북도", "52"}, {"전북도", "52"},
            };
            for (const auto& e : extra) a[e[0]] = e[1];
            return a;
        }();
        return m;
    }

    // 시·군과 이름이 하나뿐인 구(중구·동구·서구·남구·북구·강서구처럼 여러 곳에 있는 이름은 뺐다)
    // "광주시"(경기)와 "광주광역시"는 다르다. 고성군은 강원·경남 둘 다.
    const std::multimap<std::string, std::string>& sigungu() {
        static const std::multimap<std::string, std::string> m = [] {
            const char* t[][2] = {
                {"11", "종로구 용산구 성동구 광진구 동대문구 중랑구 성북구 강북구 도봉구 노원구 은평구 서대문구 마포구 양천구 "
                       "구로구 금천구 영등포구 동작구 관악구 서초구 강남구 송파구 강동구"},
                {"26", "영도구 부산진구 동래구 해운대구 사하구 금정구 연제구 수영구 사상구 기장군"},
                {"27", "수성구 달서구 달성군 군위군"},
                {"28", "미추홀구 연수구 남동구 부평구 계양구 강화군 옹진군 제물포구 영종구 검단구"},
                {"29", "광산구"},
                {"30", "유성구 대덕구"},
                {"31", "울주군"},
                {"41", "수원시 성남시 의정부시 안양시 부천시 광명시 평택시 동두천시 안산시 고양시 과천시 구리시 남양주시 오산시 "
                       "시흥시 군포시 의왕시 하남시 용인시 파주시 이천시 안성시 김포시 화성시 광주시 양주시 포천시 여주시 "
                       "연천군 가평군 양평군 장안구 권선구 팔달구 영통구 수정구 중원구 분당구 만안구 동안구 원미구 소사구 오정구 "
                       "상록구 단원구 덕양구 일산동구 일산서구 처인구 기흥구 수지구 만세구 효행구 병점구 동탄구"},
                {"43", "청주시 충주시 제천시 보은군 옥천군 영동군 증평군 진천군 괴산군 음성군 단양군 상당구 서원구 흥덕구 청원구"},
                {"44", "천안시 공주시 보령시 아산시 서산시 논산시 계룡시 당진시 금산군 부여군 서천군 청양군 홍성군 예산군 태안군 "
                       "동남구 서북구"},
                {"46", "목포시 여수시 순천시 나주시 광양시 담양군 곡성군 구례군 고흥군 보성군 화순군 장흥군 강진군 해남군 영암군 "
                       "무안군 함평군 영광군 장성군 완도군 진도군 신안군"},
                {"47", "포항시 경주시 김천시 안동시 구미시 영주시 영천시 상주시 문경시 경산시 의성군 청송군 영양군 영덕군 청도군 "
                       "고령군 성주군 칠곡군 예천군 봉화군 울진군 울릉군"},
                {"48", "창원시 진주시 통영시 사천시 김해시 밀양시 거제시 양산시 의령군 함안군 창녕군 고성군 남해군 하동군 산청군 "
                       "함양군 거창군 합천군 의창구 성산구 마산합포구 마산회원구 진해구"},
                {"50", "제주시 서귀포시"},
                {"51", "춘천시 원주시 강릉시 동해시 태백시 속초시 삼척시 홍천군 횡성군 영월군 평창군 정선군 철원군 화천군 양구군 "
                       "인제군 고성군 양양군"},
                {"52", "전주시 군산시 익산시 정읍시 남원시 김제시 완주군 진안군 무주군 장수군 임실군 순창군 고창군 부안군 완산구 덕진구"},
            };
            std::multimap<std::string, std::string> out;
            for (const auto& row : t) {
                std::istringstream in(row[1]);
                std::string w;
                while (in >> w) out.emplace(w, row[0]);
            }
            return out;
        }();
        return m;
    }

    bool endsWith(const std::string& s, const std::string& e) {
        return s.size() >= e.size() && s.compare(s.size() - e.size(), e.size(), e) == 0;
    }
}  // namespace

std::string sidoOfWord(const std::string& word) {
    auto it = sidoAliases().find(word);
    return it == sidoAliases().end() ? std::string() : it->second;
}

std::vector<std::string> regionsOfWords(const std::vector<std::string>& words) {
    std::set<std::string> out;
    auto add = [&](const std::string& w) {
        auto r = sigungu().equal_range(w);
        bool any = false;
        for (auto it = r.first; it != r.second; ++it) { out.insert(it->second); any = true; }
        return any;
    };
    for (const auto& w : words) {
        if (w == "광주") { out.insert("29"); out.insert("41"); continue; }   // 광주광역시 · 경기 광주시
        const std::string s = sidoOfWord(w);
        if (!s.empty()) { out.insert(s); continue; }
        if (add(w)) continue;
        // "용인" → 용인시, "해운대" → 해운대구 (동·리·읍·면·로·길로 끝나는 말은 시군이 아니다)
        static const char* notPlace[] = {"동", "리", "읍", "면", "로", "길", "가"};
        bool skip = false;
        for (const char* e : notPlace) if (endsWith(w, e)) { skip = true; break; }
        if (skip || w.size() < 6) continue;   // 한 글자(3바이트)는 너무 흔하다
        for (const char* e : {"시", "군", "구"}) if (add(w + e)) break;
    }
    // 시도를 적었으면 그것만(시도 + 구 이름이 다른 시도와 겹쳐도 시도가 이긴다)
    std::set<std::string> named;
    for (const auto& w : words) { const std::string s = w == "광주" ? std::string() : sidoOfWord(w); if (!s.empty()) named.insert(s); }
    if (!named.empty()) return {named.begin(), named.end()};
    return {out.begin(), out.end()};
}

bool parseDataName(const std::string& stem, std::string& code, std::string& date) {
    const std::string key = "AL_D010_";
    std::string up = stem;
    for (char& c : up) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    const auto p = up.find(key);
    if (p == std::string::npos) return false;
    std::size_t i = p + key.size(), j = i;
    while (j < up.size() && std::isdigit(static_cast<unsigned char>(up[j]))) ++j;
    if (j - i != 2 || j >= up.size() || up[j] != '_') return false;
    std::size_t k = j + 1, l = k;
    while (l < up.size() && std::isdigit(static_cast<unsigned char>(up[l]))) ++l;
    if (l - k != 8) return false;
    code = normalizeSidoCode(up.substr(i, 2));
    date = up.substr(k, 8);
    return true;
}

std::string projectionKey(const std::string& shpPath) {
    fs::path p = fs::u8path(shpPath);
    std::error_code ec;
    std::string text;
    for (const char* e : {".prj", ".PRJ"}) {
        p.replace_extension(e);
        if (!fs::exists(p, ec)) continue;
        std::ifstream in(p, std::ios::binary);
        std::ostringstream ss;
        ss << in.rdbuf();
        text = ss.str();
        break;
    }
    if (text.empty()) return {};
    // PROJECTION["…"] 과 PARAMETER["이름", 값] 들만 — 같은 좌표계를 다르게 쓴 글(공백·이름)이 달라도 같게
    std::string key;
    auto grab = [&](const std::string& tag) {
        std::size_t pos = 0;
        while ((pos = text.find(tag, pos)) != std::string::npos) {
            const std::size_t end = text.find(']', pos);
            if (end == std::string::npos) break;
            std::string item = text.substr(pos + tag.size(), end - pos - tag.size());
            std::string norm;
            for (char c : item) if (c != ' ' && c != '"' && c != '\t') norm += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            // 값은 소수 6자리로
            const auto comma = norm.find(',');
            if (comma != std::string::npos) {
                char v[64];
                std::snprintf(v, sizeof v, "%.6f", std::atof(norm.c_str() + comma + 1));
                norm = norm.substr(0, comma + 1) + v;
            }
            key += norm + ";";
            pos = end;
        }
    };
    grab("PROJECTION[");
    grab("PARAMETER[");
    if (key.empty()) {   // 투영 없는 경위도
        for (char c : text) if (c != ' ' && c != '\t' && c != '\n' && c != '\r') key += c;
    }
    return key;
}

std::vector<ShpFile> DataIndex::all() const {
    std::vector<ShpFile> out;
    for (const auto& s : sets) out.insert(out.end(), s.files.begin(), s.files.end());
    return out;
}

std::vector<ShpFile> DataIndex::forRegions(const std::vector<std::string>& codes) const {
    if (codes.empty()) return all();
    std::vector<ShpFile> out;
    for (const auto& s : sets) {
        const bool want = s.code.empty() || std::find(codes.begin(), codes.end(), s.code) != codes.end();
        if (want) out.insert(out.end(), s.files.begin(), s.files.end());
    }
    return out;
}

bool DataIndex::has(const std::string& code) const {
    const std::string c = normalizeSidoCode(code);
    for (const auto& s : sets) if (s.code == c) return true;
    return false;
}

std::string DataIndex::summary() const {
    std::string out;
    int unknown = 0;
    for (const auto& s : sets) {
        if (s.code.empty()) { ++unknown; continue; }
        if (!out.empty()) out += " · ";
        out += sidoShort(s.code);
    }
    if (unknown) out += (out.empty() ? "" : " · ") + std::string("시도 모름 ") + std::to_string(unknown);
    return out.empty() ? std::string("없음") : out;
}

DataIndex indexData(const std::vector<ShpFile>& files) {
    struct Item { ShpFile f; std::string code, date; };
    std::vector<Item> items;
    for (const auto& f : files) {
        Item it{f, {}, {}};
        const std::string stem = fs::u8path(f.shp).stem().u8string();
        if (!parseDataName(stem, it.code, it.date)) {
            // 이름이 바뀐 파일 — 법정동 코드(A3) 앞 두 자리
            const std::string a3 = firstRecordField(f, "A3");
            if (a3.size() >= 2 && std::isdigit(static_cast<unsigned char>(a3[0])) && std::isdigit(static_cast<unsigned char>(a3[1])))
                it.code = normalizeSidoCode(a3.substr(0, 2));
            if (sidoFull(it.code) == it.code) it.code.clear();   // 표에 없는 코드
        }
        items.push_back(std::move(it));
    }
    // 시도마다 가장 새 날짜
    std::map<std::string, std::string> newest;
    for (const auto& it : items)
        if (!it.code.empty() && it.date > newest[it.code]) newest[it.code] = it.date;
    DataIndex idx;
    std::map<std::string, std::size_t> setOf;   // code|date → sets 의 몇 번째
    for (const auto& it : items) {
        if (!it.code.empty() && it.date != newest[it.code]) { idx.superseded.push_back(it.f.shp); continue; }
        const std::string proj = projectionKey(it.f.shp);
        const std::string key = it.code.empty() ? "?" + it.f.shp : it.code + "|" + it.date + "|" + proj;
        auto found = setOf.find(key);
        if (found == setOf.end()) {
            setOf[key] = idx.sets.size();
            idx.sets.push_back(DataSet{it.code, it.date, {it.f}, proj});
        } else {
            idx.sets[found->second].files.push_back(it.f);
        }
    }
    std::stable_sort(idx.sets.begin(), idx.sets.end(), [](const DataSet& a, const DataSet& b) {
        if (a.code.empty() != b.code.empty()) return b.code.empty();
        return a.code < b.code;
    });
    return idx;
}

std::vector<std::vector<ShpFile>> filesByProjection(const DataIndex& idx) {
    std::vector<std::string> keys;
    std::vector<std::vector<ShpFile>> groups;
    std::vector<ShpFile> unknown;
    for (const auto& s : idx.sets) {
        if (s.proj.empty()) { unknown.insert(unknown.end(), s.files.begin(), s.files.end()); continue; }
        auto k = std::find(keys.begin(), keys.end(), s.proj);
        if (k == keys.end()) { keys.push_back(s.proj); groups.emplace_back(); k = keys.end() - 1; }
        auto& g = groups[static_cast<std::size_t>(k - keys.begin())];
        g.insert(g.end(), s.files.begin(), s.files.end());
    }
    if (groups.empty()) groups.emplace_back();
    groups.front().insert(groups.front().end(), unknown.begin(), unknown.end());
    if (groups.front().empty()) groups.clear();
    return groups;
}

// ── zip ───────────────────────────────────────────────────────────────────
std::vector<std::string> downloadFolders() {
    std::vector<std::string> out;
#ifdef _WIN32
    const char* home = std::getenv("USERPROFILE");
#else
    const char* home = std::getenv("HOME");
#endif
    if (!home) return out;
    const fs::path h = fs::u8path(home);
    out.push_back((h / "Downloads").u8string());
    out.push_back((h / "Desktop").u8string());
#ifdef __APPLE__
    out.push_back((h / "Library" / "Mobile Documents" / "com~apple~CloudDocs" / "Downloads").u8string());
    out.push_back((h / "Library" / "Mobile Documents" / "com~apple~CloudDocs").u8string());
#endif
    return out;
}

std::vector<ZipFound> findNewZips(const DataIndex& have, const std::vector<std::string>& extraFolders) {
    std::map<std::string, std::string> haveDate;   // 시도 → 가진 날짜
    for (const auto& s : have.sets) if (!s.code.empty()) haveDate[s.code] = std::max(haveDate[s.code], s.date);
    std::map<std::string, ZipFound> best;          // 시도 → 가장 새 zip
    auto folders = downloadFolders();
    folders.insert(folders.end(), extraFolders.begin(), extraFolders.end());
    for (const auto& folder : folders) {
        std::error_code ec;
        for (fs::directory_iterator it(fs::u8path(folder), fs::directory_options::skip_permission_denied, ec), end; it != end;
             it.increment(ec)) {
            if (ec) break;
            if (!it->is_regular_file(ec)) continue;
            std::string ext = it->path().extension().u8string();
            for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext != ".zip") continue;
            ZipFound z;
            if (!parseDataName(it->path().stem().u8string(), z.code, z.date)) continue;
            if (haveDate.count(z.code) && haveDate[z.code] >= z.date) continue;
            z.path = it->path().u8string();
            auto& b = best[z.code];
            if (b.path.empty() || z.date > b.date || (z.date == b.date && z.path.size() < b.path.size())) b = z;   // " 2.zip" 보다 원본
        }
    }
    std::vector<ZipFound> out;
    for (auto& [code, z] : best) out.push_back(z);
    return out;
}

namespace {
    bool runUnzip(const fs::path& zip, const fs::path& dir, std::string* err) {
#ifdef _WIN32
        // Windows 10+ 의 tar 가 zip 을 푼다
        const std::wstring cmd = L"tar -xf \"" + zip.wstring() + L"\" -C \"" + dir.wstring() + L"\"";
        const int rc = _wsystem(cmd.c_str());
        if (rc != 0) { if (err) *err = "tar 가 " + std::to_string(rc) + " 로 끝남"; return false; }
        return true;
#else
        const std::string z = zip.u8string(), d = dir.u8string();
        // 셸을 거치지 않는다(경로의 공백·따옴표를 그대로)
        char a0[] = "unzip", a1[] = "-o", a2[] = "-q", a4[] = "-d";
        std::vector<char> zs(z.begin(), z.end()), ds(d.begin(), d.end());
        zs.push_back(0);
        ds.push_back(0);
        char* argv[] = {a0, a1, a2, zs.data(), a4, ds.data(), nullptr};
        pid_t pid = 0;
        if (posix_spawnp(&pid, "unzip", nullptr, nullptr, argv, environ) != 0) { if (err) *err = "unzip 을 못 띄움"; return false; }
        int status = 0;
        if (waitpid(pid, &status, 0) < 0) { if (err) *err = "unzip 을 기다리지 못함"; return false; }
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            if (err) *err = "unzip 이 " + std::to_string(WIFEXITED(status) ? WEXITSTATUS(status) : -1) + " 로 끝남";
            return false;
        }
        return true;
#endif
    }
}  // namespace

bool unzipInto(const std::string& zip, const std::string& dir, std::string* err) {
    std::error_code ec;
    fs::create_directories(fs::u8path(dir), ec);
    return runUnzip(fs::u8path(zip), fs::u8path(dir), err);
}

bool extractZip(const ZipFound& z, const std::string& destRoot, std::string* outDir, std::string* err) {
    std::error_code ec;
    const fs::path root = fs::u8path(destRoot);
    fs::create_directories(root, ec);
    const std::string name = "AL_D010_" + z.code + "_" + z.date;
    fs::path target = root / name;
    for (int n = 2; fs::exists(target, ec); ++n) target = root / (name + "_" + std::to_string(n));   // 지우지 않고 옆에
    const fs::path part = root / (target.filename().u8string() + ".part");
    fs::remove_all(part, ec);   // 앞서 끊긴 것
    fs::create_directories(part, ec);
    if (ec) { if (err) *err = "폴더를 못 만듦: " + part.u8string(); return false; }
    if (!runUnzip(fs::u8path(z.path), part, err)) { fs::remove_all(part, ec); return false; }
    fs::rename(part, target, ec);
    if (ec) { if (err) *err = "이름을 못 바꿈: " + ec.message(); return false; }
    if (outDir) *outDir = target.u8string();
    return true;
}

}  // namespace site
