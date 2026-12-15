// 층 윤곽 + 인테리어 컨셉 → 가구 배치(가상). 설명은 interior_layout.h
#include "interior_layout.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

namespace site {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kInset = 0.3;    // 윤곽에서 들여 놓기(벽 두께·마감)
constexpr double kCorr = 1.2;     // 방 앞 복도
constexpr double kWallT = 0.1, kWallH = 2.4, kDoor = 0.9;

// ── 업종 낱말 표 ─────────────────────────────────────────────────────────────
enum class RuleKind { Hall, Room, Lounge, Locker };
struct Rule {
    std::vector<const char*> words;
    RuleKind kind = RuleKind::Hall;
    Furn unit;          // Hall
    double clear = 1.0; // Hall
    RoomSpec room;      // Room
    bool lockers = false;   // 이 업종이면 탈의실 2
    bool bar = false;       // 카운터 대신 바
    double kitchen = 0;     // 주방 넓이 몫(음식점)
};

Rule hall(std::vector<const char*> w, Furn unit, double clear, bool lockers = false, bool bar = false) {
    Rule r;
    r.words = std::move(w);
    r.kind = RuleKind::Hall;
    r.unit = std::move(unit);
    r.clear = clear;
    r.lockers = lockers;
    r.bar = bar;
    return r;
}
// 음식점 — 홀에 4인 식탁(의자 자리를 띄움에 넣음), 입구에 계산대, 안쪽 끝에 주방
Rule food(std::vector<const char*> w, double kitchen) {
    Rule r = hall(std::move(w), {"4인 식탁", 1.2, 0.7, 0.75, {0.72, 0.55, 0.40}}, 1.2);
    r.kitchen = kitchen;
    return r;
}
Rule room(std::vector<const char*> w, RoomSpec spec) {
    Rule r;
    r.words = std::move(w);
    r.kind = RuleKind::Room;
    r.room = std::move(spec);
    return r;
}
Rule plain(std::vector<const char*> w, RuleKind k) {
    Rule r;
    r.words = std::move(w);
    r.kind = k;
    return r;
}

// 업종 설정표 — 가구 크기(m)·띄움은 흔한 제품·동선 기준의 어림값
const std::vector<Rule>& rules() {
    static const std::vector<Rule> r = {
        hall({"필라테스"}, {"리포머", 2.4, 0.7, 0.45, {0.86, 0.74, 0.58}}, 0.9, true),
        hall({"요가"}, {"요가 매트", 1.8, 0.6, 0.03, {0.52, 0.76, 0.64}}, 0.5, true),
        hall({"헬스", "피트니스", "트레이닝", "PT샵", "GYM"}, {"운동기구", 1.8, 0.9, 1.4, {0.38, 0.40, 0.46}}, 1.0, true),
        hall({"카페", "커피", "베이커리", "디저트"}, {"4인 테이블", 0.8, 0.8, 0.75, {0.70, 0.54, 0.40}}, 1.3, false, true),
        hall({"공유오피스", "사무실", "오피스", "스타트업"}, {"책상", 1.4, 0.7, 0.73, {0.86, 0.86, 0.80}}, 0.9),
        hall({"네일"}, {"네일 테이블", 1.2, 0.5, 0.75, {0.92, 0.70, 0.76}}, 1.0),
        hall({"미용실", "헤어", "살롱"}, {"미용 의자", 0.7, 0.7, 1.0, {0.30, 0.30, 0.32}}, 1.0),
        food({"음식점", "식당", "레스토랑", "밥집", "백반", "한식", "중식", "중국집", "일식", "양식", "분식", "김밥", "치킨", "국밥", "해장국",
              "감자탕", "고깃집", "삼겹살", "갈비", "한우", "곱창", "족발", "보쌈", "찜닭", "닭갈비", "냉면", "국수", "칼국수", "라멘", "우동",
              "돈까스", "돈가스", "초밥", "횟집", "파스타", "피자", "버거", "햄버거", "마라탕", "쌀국수", "샤브샤브", "뷔페", "도시락", "떡볶이"},
             0.30),
        food({"술집", "주점", "이자카야", "포차", "호프", "맥주", "와인바", "펍"}, 0.20),
        room({"피부관리", "피부", "에스테틱", "마사지", "관리실", "기기실", "스파"}, {"관리실", "bed", 3.0, 3.6, 3}),
        room({"상담"}, {"상담실", "table", 3.0, 3.0, 1}),
        room({"회의실", "미팅룸"}, {"회의실", "table", 4.0, 3.6, 1}),
        plain({"휴식", "라운지", "대기", "쉬는", "쉼", "휴게"}, RuleKind::Lounge),
        plain({"탈의실", "샤워", "락커", "라커"}, RuleKind::Locker),
    };
    return r;
}

bool isSep(const std::string& s, std::size_t i, std::size_t& len) {
    const char c = s[i];
    if (c == '+' || c == ',' || c == '/' || c == ';' || c == '\n' || c == '&') { len = 1; return true; }
    if (s.compare(i, 2, "\xC2\xB7") == 0) { len = 2; return true; }   // ·
    for (const char* w : {"\xEB\xB0\x8F", "\xEA\xB7\xB8\xEB\xA6\xAC\xEA\xB3\xA0"}) {   // 및 · 그리고
        if (s.compare(i, std::strlen(w), w) == 0) { len = std::strlen(w); return true; }
    }
    return false;
}

struct Hit { std::size_t pos; std::size_t rule; std::string word; };

}  // namespace

std::string knownConceptWords() {
    std::string s;
    for (const auto& r : rules()) {
        if (!s.empty()) s += " · ";
        s += r.words.front();
    }
    return s;
}

InteriorProgram parseConcept(const std::string& text) {
    InteriorProgram p;
    p.concept = text;
    p.counter = {"카운터", 1.8, 0.6, 1.05, {0.96, 0.96, 0.96}};
    // 토막(구분자로 나눔) 번호
    std::vector<int> seg(text.size() + 1, 0);
    {
        int k = 0;
        for (std::size_t i = 0; i < text.size();) {
            std::size_t len = 0;
            if (isSep(text, i, len)) { ++k; for (std::size_t j = 0; j < len; ++j) seg[i + j] = k; i += len; continue; }
            seg[i++] = k;
        }
        seg[text.size()] = k;
    }
    // 낱말 자리
    std::vector<Hit> hits;
    for (std::size_t ri = 0; ri < rules().size(); ++ri)
        for (const char* w : rules()[ri].words)
            for (std::size_t pos = text.find(w); pos != std::string::npos; pos = text.find(w, pos + 1)) {
                bool covered = false;   // "관리실" 안의 "관리실"·"피부관리" 겹침 — 같은 규칙이면 하나로
                for (const auto& h : hits) if (h.rule == ri && pos < h.pos + h.word.size() && h.pos < pos + std::strlen(w)) covered = true;
                if (!covered) hits.push_back({pos, ri, w});
            }
    std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.pos < b.pos; });
    // 숫자 → 같은 토막에서 바로 앞 낱말(없으면 뒤 낱말)
    std::vector<int> count(rules().size(), 0);
    bool orphanRooms = false;
    int orphanCount = 0;
    for (std::size_t i = 0; i < text.size();) {
        if (!std::isdigit(static_cast<unsigned char>(text[i]))) { ++i; continue; }
        std::size_t j = i;
        while (j < text.size() && std::isdigit(static_cast<unsigned char>(text[j]))) ++j;
        const int n = std::atoi(text.substr(i, j - i).c_str());
        // "3층" · "24시(간)" · "30평" · "2년" · "10분" 은 개수가 아니다
        {
            std::size_t k = j;
            if (k < text.size() && text[k] == ' ') ++k;
            bool unit = false;
            for (const char* u : {"\xEC\xB8\xB5", "\xEC\x8B\x9C", "\xED\x8F\x89", "\xEB\x85\x84", "\xEB\xB6\x84", "m", "\xE3\x8E\xA1"})   // 층 시 평 년 분 m ㎡
                if (text.compare(k, std::strlen(u), u) == 0) unit = true;
            if (unit) { i = j; continue; }
        }
        // "방 2개" · "2개의 방" · "룸 3" · "2실" — 방 개수는 방 업종(피부관리 …)에, 없으면 개인룸으로
        auto before = [&](const char* w) {   // 숫자 바로 앞(빈칸 하나 허용)이 w
            const std::size_t L = std::strlen(w);
            std::size_t e = i;
            if (e > 0 && text[e - 1] == ' ') --e;
            return e >= L && text.compare(e - L, L, w) == 0;
        };
        auto after = [&](const char* w) {    // 숫자 뒤(빈칸 허용) "개"·"개의"·"개 " 다음이 w
            std::size_t k = j;
            while (k < text.size() && text[k] == ' ') ++k;
            if (text.compare(k, 3, "\xEA\xB0\x9C") == 0) k += 3;            // 개
            if (text.compare(k, 3, "\xEC\x9D\x98") == 0) k += 3;            // 의
            while (k < text.size() && text[k] == ' ') ++k;
            return text.compare(k, std::strlen(w), w) == 0;
        };
        const bool roomNumber = before("\xEB\xB0\xA9") || before("\xEB\xA3\xB8") || after("\xEB\xB0\xA9") || after("\xEB\xA3\xB8") ||
                                after("\xEC\x8B\xA4");   // 방 · 룸 · 실
        const Hit* best = nullptr;
        if (roomNumber) {
            for (const auto& h : hits) if (rules()[h.rule].kind == RuleKind::Room && seg[h.pos] == seg[i] && (!best || h.pos > i)) { best = &h; if (h.pos > i) break; }
            if (!best) for (const auto& h : hits) if (rules()[h.rule].kind == RuleKind::Room) { best = &h; break; }
        } else {
            for (const auto& h : hits) if (h.pos < i && seg[h.pos] == seg[i]) best = &h;
            if (!best) for (const auto& h : hits) if (h.pos > i && seg[h.pos] == seg[i]) { best = &h; break; }
        }
        if (best) count[best->rule] = n;
        else {
            orphanCount = n;   // "방 3개" 만 — 아래에서 방 업종에 붙이거나 개인룸으로
            orphanRooms = true;
        }
        i = j;
    }
    bool lockers = false, roomsSeen = false;
    int lockerCount = 2;
    std::vector<bool> used(rules().size(), false);
    for (const auto& h : hits) {
        if (used[h.rule]) continue;
        used[h.rule] = true;
        const Rule& r = rules()[h.rule];
        p.recognized.push_back(h.word);
        switch (r.kind) {
            case RuleKind::Hall:
                if (!p.hasHall) {
                    p.hasHall = true;
                    p.hallUnit = r.unit;
                    p.hallClear = r.clear;
                    p.hallWant = count[h.rule];
                    if (r.kitchen > 0) {
                        p.kitchen = r.kitchen;
                        p.front = "계산대";
                        p.counter = {"계산대", 1.2, 0.6, 1.0, {0.96, 0.96, 0.96}};
                    }
                } else if (r.kitchen > 0) {
                    // 카페 + 브런치 식당 · 치킨 + 호프 — 홀·카운터는 첫 업종 그대로, 주방은 큰 쪽으로
                    p.kitchen = std::max(p.kitchen, r.kitchen);
                } else {
                    p.notes.push_back("홀 가구는 한 가지만 — 첫 업종(" + p.hallUnit.name + ")만 깔고 '" + h.word + "'는 뺐습니다");
                }
                if (r.lockers) lockers = true;
                if (r.bar && p.front != "계산대") p.counter = {"바", 3.0, 0.7, 1.05, {0.55, 0.42, 0.32}};
                break;
            case RuleKind::Room: {
                RoomSpec rs = r.room;
                if (count[h.rule] > 0) rs.count = std::min(count[h.rule], 12);
                // '기기실'이라고 쓴 때만 기기실 — "피부관리 기기를 두고" 는 관리실(필라테스 + 관리실 센터, 12/13 사용자)
                if (rs.style == "bed" && text.find("\xEA\xB8\xB0\xEA\xB8\xB0\xEC\x8B\xA4") != std::string::npos) rs.label = "기기실";
                p.rooms.push_back(rs);
                roomsSeen = true;
                break;
            }
            case RuleKind::Lounge: p.lounge = true; break;
            case RuleKind::Locker:
                lockers = true;
                if (count[h.rule] > 0) lockerCount = std::min(count[h.rule], 4);
                break;
        }
    }
    if (orphanRooms && orphanCount > 0) {
        const bool roomWord = text.find("\xEB\xB0\xA9") != std::string::npos || text.find("\xEB\xA3\xB8") != std::string::npos ||
                              text.find("\xEC\x8B\xA4") != std::string::npos;   // 방 · 룸 · 실
        if (roomWord) {
            if (roomsSeen) p.rooms.front().count = std::min(orphanCount, 12);
            else p.rooms.push_back({"룸", "table", 3.0, 3.0, std::min(orphanCount, 12)});
        }
    }
    if (lockers) p.rooms.push_back({"탈의실", "locker", 2.2, 3.6, lockerCount});
    if (p.recognized.empty() && p.rooms.empty())
        p.notes.push_back("알아들은 업종이 없어 리셉션만 놓았습니다 — 아는 낱말: " + knownConceptWords());
    return p;
}

mj::Value programToJson(const InteriorProgram& p) {
    auto furn = [](const Furn& f) {
        mj::Value v = mj::Value::object();
        v.set("name", mj::Value::of(f.name));
        v.set("w", mj::Value::of(f.w));
        v.set("d", mj::Value::of(f.d));
        v.set("h", mj::Value::of(f.h));
        return v;
    };
    mj::Value v = mj::Value::object();
    v.set("concept", mj::Value::of(p.concept));
    mj::Value rec = mj::Value::array();
    for (const auto& r : p.recognized) rec.a.push_back(mj::Value::of(r));
    v.set("recognized", std::move(rec));
    if (p.hasHall) {
        mj::Value h = furn(p.hallUnit);
        h.set("clear", mj::Value::of(p.hallClear));
        h.set("want", mj::Value::of(static_cast<double>(p.hallWant)));
        v.set("hall", std::move(h));
    }
    mj::Value rooms = mj::Value::array();
    for (const auto& r : p.rooms) {
        mj::Value e = mj::Value::object();
        e.set("label", mj::Value::of(r.label));
        e.set("style", mj::Value::of(r.style));
        e.set("w", mj::Value::of(r.w));
        e.set("d", mj::Value::of(r.d));
        e.set("count", mj::Value::of(static_cast<double>(r.count)));
        rooms.a.push_back(std::move(e));
    }
    v.set("rooms", std::move(rooms));
    v.set("lounge", mj::Value::flag(p.lounge));
    v.set("counter", furn(p.counter));
    v.set("kitchen", mj::Value::of(p.kitchen));
    v.set("front", mj::Value::of(p.front));
    v.set("source", mj::Value::of(p.source));
    if (!p.notes.empty()) {
        mj::Value notes = mj::Value::array();
        for (const auto& n : p.notes) notes.a.push_back(mj::Value::of(n));
        v.set("notes", std::move(notes));
    }
    return v;
}

std::vector<std::string> conceptIndustryWords() {
    std::vector<std::string> out;
    for (const auto& r : rules()) out.push_back(r.words.front());
    out.push_back("마사지");   // 피부관리 규칙 안의 낱말이지만 경쟁 분류(마사지/안마)가 따로
    return out;
}

std::string conceptRulesText() {
    char b[256];
    std::string s;
    for (const auto& r : rules()) {
        s += r.words.front();
        if (r.words.size() > 1) {
            s += "(";
            for (std::size_t i = 1; i < r.words.size(); ++i) s += (i > 1 ? "·" : "") + std::string(r.words[i]);
            s += ")";
        }
        switch (r.kind) {
            case RuleKind::Hall:
                std::snprintf(b, sizeof b, ": 홀 가구 %s %.1f×%.1f m 높이 %.2f m, 가구 사이 %.1f m", r.unit.name.c_str(), r.unit.w, r.unit.d, r.unit.h, r.clear);
                s += b;
                if (r.lockers) s += ", 탈의실 2";
                if (r.bar) s += ", 카운터 대신 바 3.0×0.7 m";
                if (r.kitchen > 0) {
                    std::snprintf(b, sizeof b, ", 카운터 대신 계산대 1.2×0.6 m, 주방 kitchen=%.2f(사용 영역 넓이 몫)", r.kitchen);
                    s += b;
                }
                break;
            case RuleKind::Room:
                std::snprintf(b, sizeof b, ": 방 '%s' style=%s %.1f×%.1f m, 기본 %d개", r.room.label.c_str(), r.room.style.c_str(), r.room.w, r.room.d, r.room.count);
                s += b;
                break;
            case RuleKind::Lounge: s += ": 라운지(소파·티 테이블)"; break;
            case RuleKind::Locker: s += ": 탈의실 style=locker 2.2×3.6 m"; break;
        }
        s += "\n";
    }
    return s;
}

InteriorProgram programFromJson(const mj::Value& v, const std::string& concept) {
    auto clampN = [](double x, double lo, double hi, double def) { return std::isfinite(x) && x > 0 ? std::clamp(x, lo, hi) : def; };
    InteriorProgram p;
    p.concept = concept.empty() ? v.str("concept") : concept;
    p.source = v.str("source", "claude");
    p.counter = {"카운터", 1.8, 0.6, 1.05, {0.96, 0.96, 0.96}};
    for (const auto& w : v.arr("recognized"))
        if (w.kind == mj::Value::String && !w.s.empty() && std::find(p.recognized.begin(), p.recognized.end(), w.s) == p.recognized.end())
            p.recognized.push_back(w.s);
    const mj::Value* h = v.get("hall");
    const mj::Value* hasHall = v.get("hasHall");
    p.hasHall = h && h->kind == mj::Value::Object && (!hasHall || (hasHall->kind == mj::Value::Bool && hasHall->b)) && !h->str("name").empty();
    if (p.hasHall) {
        Furn f;
        f.name = h->str("name");
        f.w = clampN(h->num("w"), 0.3, 6.0, 1.0);
        f.d = clampN(h->num("d"), 0.3, 6.0, 1.0);
        f.h = clampN(h->num("h"), 0.02, 3.0, 0.75);
        if (f.d > f.w) std::swap(f.w, f.d);   // 긴 변이 w
        f.color = {0.75, 0.72, 0.66};
        for (const auto& r : rules())
            if (r.kind == RuleKind::Hall && (r.unit.name == f.name || f.name.find(r.unit.name) != std::string::npos)) { f.color = r.unit.color; break; }
        p.hallUnit = f;
        p.hallClear = clampN(h->num("clear"), 0.3, 3.0, 1.0);
        const double want = h->num("want");
        p.hallWant = std::isfinite(want) ? std::clamp(static_cast<int>(std::lround(want)), 0, 200) : 0;
    }
    for (const auto& r : v.arr("rooms")) {
        if (r.kind != mj::Value::Object || r.str("label").empty()) continue;
        RoomSpec rs;
        rs.label = r.str("label");
        rs.style = r.str("style", "empty");
        if (rs.style != "bed" && rs.style != "table" && rs.style != "locker") rs.style = "empty";
        rs.w = clampN(r.num("w"), 1.5, 10.0, 3.0);
        rs.d = clampN(r.num("d"), 1.5, 10.0, 3.6);
        const double n = r.num("count", 1);
        rs.count = std::isfinite(n) ? std::clamp(static_cast<int>(std::lround(n)), 0, 12) : 1;
        if (rs.count == 0) continue;
        // 같은 이름은 하나로(배치가 이름으로 센다)
        auto same = std::find_if(p.rooms.begin(), p.rooms.end(), [&](const RoomSpec& e) { return e.label == rs.label; });
        if (same != p.rooms.end()) { same->count = std::min(12, same->count + rs.count); continue; }
        if (p.rooms.size() < 8) p.rooms.push_back(rs);
    }
    if (const mj::Value* l = v.get("lounge")) p.lounge = l->kind == mj::Value::Bool && l->b;
    if (const mj::Value* c = v.get("counter"); c && c->kind == mj::Value::Object && !c->str("name").empty()) {
        p.counter.name = c->str("name");
        p.counter.w = clampN(c->num("w"), 0.6, 6.0, 1.8);
        p.counter.d = clampN(c->num("d"), 0.3, 1.5, 0.6);
        p.counter.h = clampN(c->num("h"), 0.4, 1.4, 1.05);
        if (p.counter.name.find("바") != std::string::npos) p.counter.color = {0.55, 0.42, 0.32};
    }
    for (const auto& n : v.arr("notes"))
        if (n.kind == mj::Value::String && !n.s.empty() && p.notes.size() < 8) p.notes.push_back(n.s);
    // 주방 — 값이 있으면 그대로(0 ~ 0.5), 없으면(주방 전에 남긴 설정표) 낱말 표에서
    if (const mj::Value* k = v.get("kitchen"); k && k->kind == mj::Value::Number && std::isfinite(k->n)) p.kitchen = std::clamp(k->n, 0.0, 0.5);
    else p.kitchen = parseConcept(p.concept).kitchen;
    if (p.kitchen > 0 && p.kitchen < 0.1) p.kitchen = 0.1;
    p.front = v.str("front", p.kitchen > 0 ? "계산대" : "리셉션");
    if (p.front.empty() || p.front.size() > 24) p.front = "리셉션";
    return p;
}

// ── 사용 가능 영역 ───────────────────────────────────────────────────────────
namespace {

using Ring = std::vector<std::pair<double, double>>;

struct Rect { double area = 0, u0 = 0, v0 = 0, u1 = 0, v1 = 0; };

// 지역 고리들(짝홀) 안 가장 큰 축 정렬 직사각형 — 격자 칸 가운데가 안이면 칠함
Rect largestRect(const std::vector<Ring>& rings) {
    double minU = 1e300, minV = 1e300, maxU = -1e300, maxV = -1e300;
    for (const auto& r : rings)
        for (const auto& p : r) {
            minU = std::min(minU, p.first); maxU = std::max(maxU, p.first);
            minV = std::min(minV, p.second); maxV = std::max(maxV, p.second);
        }
    if (maxU <= minU || maxV <= minV) return {};
    const double cs = std::max(0.25, std::sqrt((maxU - minU) * (maxV - minV) / 250000.0));
    const int nx = static_cast<int>(std::ceil((maxU - minU) / cs)), ny = static_cast<int>(std::ceil((maxV - minV) / cs));
    std::vector<int> height(static_cast<std::size_t>(nx), 0);
    std::vector<char> row(static_cast<std::size_t>(nx));
    std::vector<double> xs;
    Rect best;
    std::vector<int> stack;
    for (int j = 0; j < ny; ++j) {
        const double y = minV + (j + 0.5) * cs;
        xs.clear();
        for (const auto& r : rings)
            for (std::size_t k = 0; k < r.size(); ++k) {
                const auto& a = r[k];
                const auto& b = r[(k + 1) % r.size()];
                if ((a.second <= y) == (b.second <= y)) continue;
                xs.push_back(a.first + (y - a.second) * (b.first - a.first) / (b.second - a.second));
            }
        std::sort(xs.begin(), xs.end());
        std::fill(row.begin(), row.end(), 0);
        for (std::size_t k = 0; k + 1 < xs.size(); k += 2) {
            const int c0 = std::max(0, static_cast<int>(std::ceil((xs[k] - minU) / cs - 0.5)));
            const int c1 = std::min(nx - 1, static_cast<int>(std::floor((xs[k + 1] - minU) / cs - 0.5)));
            for (int c = c0; c <= c1; ++c) row[static_cast<std::size_t>(c)] = 1;
        }
        for (int c = 0; c < nx; ++c) height[static_cast<std::size_t>(c)] = row[static_cast<std::size_t>(c)] ? height[static_cast<std::size_t>(c)] + 1 : 0;
        // 막대그래프 최대 직사각형
        stack.clear();
        for (int c = 0; c <= nx; ++c) {
            const int h = c < nx ? height[static_cast<std::size_t>(c)] : 0;
            while (!stack.empty() && height[static_cast<std::size_t>(stack.back())] >= h) {
                const int top = stack.back();
                stack.pop_back();
                const int hh = height[static_cast<std::size_t>(top)];
                const int left = stack.empty() ? 0 : stack.back() + 1;
                const double area = static_cast<double>(hh) * (c - left) * cs * cs;
                if (hh > 0 && area > best.area) {
                    best.area = area;
                    best.u0 = minU + left * cs;
                    best.u1 = minU + c * cs;
                    best.v0 = minV + (j - hh + 1) * cs;
                    best.v1 = minV + (j + 1) * cs;
                }
            }
            stack.push_back(c);
        }
    }
    return best;
}

std::vector<Ring> toLocal(const std::vector<Ring>& rings, double ox, double oy, double ax, double ay) {
    std::vector<Ring> out;
    for (const auto& r : rings) {
        Ring q;
        for (const auto& p : r) {
            const double dx = p.first - ox, dy = p.second - oy;
            q.emplace_back(dx * ax + dy * ay, -dx * ay + dy * ax);
        }
        out.push_back(std::move(q));
    }
    return out;
}

void addBox(FloorPlan& fp, const char* cat, const std::string& label, double u0, double v0, double u1, double v1, double h,
            double z0, Rgb3 c) {
    if (u1 - u0 <= 1e-3 || v1 - v0 <= 1e-3) return;
    PlanBox b;
    b.cat = cat;
    b.label = label;
    b.u = 0.5 * (u0 + u1);
    b.v = 0.5 * (v0 + v1);
    b.w = u1 - u0;
    b.d = v1 - v0;
    b.h = h;
    b.z0 = z0;
    b.color = c;
    fp.boxes.push_back(std::move(b));
}

void addFurn(FloorPlan& fp, const Furn& f, double cu, double cv, bool rotated) {
    const double w = rotated ? f.d : f.w, d = rotated ? f.w : f.d;
    addBox(fp, "furn", f.name, cu - w / 2, cv - d / 2, cu + w / 2, cv + d / 2, f.h, 0, f.color);
}

// 구역들에서 막힌 직사각형(blk)을 빼고 남은 조각 — 왼쪽(u 작은)·오른쪽은 통째로, 위·아래 조각은 왼·오른 조각과 clear 만큼 띄운다
// (조각마다 따로 격자를 깔아도 가구끼리 붙지 않게). 1 m 보다 좁은 조각은 버린다
std::vector<Rect> cutAround(const std::vector<Rect>& areas, const Rect& blk, double clear) {
    std::vector<Rect> out;
    auto keep = [&](const Rect& r) { if (r.u1 - r.u0 > 1.0 && r.v1 - r.v0 > 1.0) out.push_back(r); };
    for (const auto& a : areas) {
        if (a.u1 <= blk.u0 || a.u0 >= blk.u1 || a.v1 <= blk.v0 || a.v0 >= blk.v1) { out.push_back(a); continue; }
        const Rect L{0, a.u0, a.v0, blk.u0, a.v1}, R{0, blk.u1, a.v0, a.u1, a.v1};
        const bool hasL = L.u1 - L.u0 > 1.0, hasR = R.u1 - R.u0 > 1.0;
        keep(L);
        keep(R);
        const double mu0 = std::max(a.u0, blk.u0) + (hasL ? clear : 0), mu1 = std::min(a.u1, blk.u1) - (hasR ? clear : 0);
        keep({0, mu0, a.v0, mu1, blk.v0});
        keep({0, mu0, blk.v1, mu1, a.v1});
    }
    return out;
}

// 직사각형에 가구를 격자로 — 놓은 수
int packGrid(FloorPlan& fp, Rect r, const Furn& f, double clear, int want, int dir = 0) {
    const double W = r.u1 - r.u0, D = r.v1 - r.v0;
    if (W <= 0 || D <= 0) return 0;
    int bestN = 0, bestNu = 0;
    bool bestRot = false;
    for (int o = 0; o < 2; ++o) {
        // dir 1 = 긴 변(w)을 u(입구 → 안쪽)로 · 2 = v 로(입구와 나란히). 가구 w 가 d 보다 짧으면 반대로 본다
        if (dir != 0) { const bool longU = (o == 0) == (f.w >= f.d); if (longU != (dir == 1)) continue; }
        const double w = o ? f.d : f.w, d = o ? f.w : f.d;
        const int nu = static_cast<int>(std::floor((W + clear) / (w + clear) + 1e-9));
        const int nv = static_cast<int>(std::floor((D + clear) / (d + clear) + 1e-9));
        if (nu > 0 && nv > 0 && nu * nv > bestN) { bestN = nu * nv; bestNu = nu; bestRot = o == 1; }
    }
    if (bestN == 0) return 0;
    int n = want > 0 ? std::min(want, bestN) : bestN;
    // 놓을 수만큼 줄 수를 줄여 가운데로
    const int rows = (n + bestNu - 1) / bestNu;
    const int cols = std::min(bestNu, n);
    const double w = bestRot ? f.d : f.w, d = bestRot ? f.w : f.d;
    const double gw = cols * w + (cols - 1) * clear, gd = rows * d + (rows - 1) * clear;
    const double su = r.u0 + (W - gw) / 2 + w / 2, sv = r.v0 + (D - gd) / 2 + d / 2;
    int placed = 0;
    for (int j = 0; j < rows && placed < n; ++j)
        for (int i = 0; i < cols && placed < n; ++i, ++placed) addFurn(fp, f, su + i * (w + clear), sv + j * (d + clear), bestRot);
    return placed;
}

std::string fmt1(double x) {
    char b[32];
    std::snprintf(b, sizeof b, "%.1f", x);
    return b;
}

}  // namespace

FloorPlan layoutFloor(const std::vector<Ring>& rings, const InteriorProgram& prog) {
    FloorPlan fp;
    double minX = 1e300, minY = 1e300, maxX = -1e300, maxY = -1e300;
    for (const auto& r : rings)
        for (const auto& p : r) {
            minX = std::min(minX, p.first); maxX = std::max(maxX, p.first);
            minY = std::min(minY, p.second); maxY = std::max(maxY, p.second);
        }
    if (rings.empty() || maxX <= minX) { fp.error = "윤곽이 없습니다"; return fp; }
    fp.ox = 0.5 * (minX + maxX);
    fp.oy = 0.5 * (minY + maxY);

    // 방향 후보 — 변 방향(90° 접기)마다 길이 합, 긴 차례 8개 + 0°
    std::vector<std::pair<double, double>> dirs;   // 각 · 길이 합
    for (const auto& r : rings)
        for (std::size_t k = 0; k < r.size(); ++k) {
            const auto& a = r[k];
            const auto& b = r[(k + 1) % r.size()];
            const double len = std::hypot(b.first - a.first, b.second - a.second);
            if (len < 1.0) continue;
            double ang = std::fmod(std::atan2(b.second - a.second, b.first - a.first), kPi / 2);
            if (ang < 0) ang += kPi / 2;
            bool merged = false;
            for (auto& d : dirs) {
                double diff = std::fabs(d.first - ang);
                diff = std::min(diff, kPi / 2 - diff);
                if (diff < kPi / 360) { d.second += len; merged = true; break; }
            }
            if (!merged) dirs.emplace_back(ang, len);
        }
    std::sort(dirs.begin(), dirs.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    if (dirs.size() > 8) dirs.resize(8);
    dirs.emplace_back(0.0, 0.0);
    Rect best;
    double bestAng = 0;
    for (const auto& d : dirs) {
        const Rect r = largestRect(toLocal(rings, fp.ox, fp.oy, std::cos(d.first), std::sin(d.first)));
        if (r.area > best.area * 1.001) { best = r; bestAng = d.first; }
    }
    fp.ax = std::cos(bestAng);
    fp.ay = std::sin(bestAng);
    double u0 = best.u0 + kInset, v0 = best.v0 + kInset, u1 = best.u1 - kInset, v1 = best.v1 - kInset;
    if (u1 - u0 < 2.0 || v1 - v0 < 2.0) {
        fp.error = "윤곽 안에 쓸 만한 직사각형이 없습니다(" + fmt1(std::max(0.0, u1 - u0)) + " × " + fmt1(std::max(0.0, v1 - v0)) + " m)";
        return fp;
    }
    // 긴 변을 u 로: 지역 축을 90° 돌린다(새 u = 옛 v, 새 v = −옛 u)
    if (v1 - v0 > u1 - u0) {
        const double nax = -fp.ay, nay = fp.ax;
        fp.ax = nax;
        fp.ay = nay;
        const double a = u0, b = u1;
        u0 = v0; u1 = v1; v0 = -b; v1 = -a;
    }
    fp.u0 = u0; fp.v0 = v0; fp.u1 = u1; fp.v1 = v1;
    fp.ringsLocal = toLocal(rings, fp.ox, fp.oy, fp.ax, fp.ay);
    // 배치 방향 — 기준 모양(입구 = u 작은 끝, 방 줄 = v 큰 쪽)으로 배치한 뒤 사용 영역의 대칭(돌리기·뒤집기)으로 옮긴다.
    // 입구가 긴 변(v 쪽)이면 기준 직사각형을 90° 돌려(가로·세로 바꿔) 배치한다
    const int entry = prog.entrySide >= 0 && prog.entrySide <= 3 ? prog.entrySide : 0;
    const bool flip = prog.roomsFlip, quarter = entry >= 2;
    const double cu = 0.5 * (u0 + u1), cv = 0.5 * (v0 + v1), hu = 0.5 * (u1 - u0), hv = 0.5 * (v1 - v0);
    if (quarter) { u0 = cu - hv; u1 = cu + hv; v0 = cv - hu; v1 = cv + hu; }
    double W = u1 - u0, D = v1 - v0;

    // 바닥(사용 가능 영역)
    addBox(fp, "floor", "사용 가능 영역", u0, v0, u1, v1, 0.02, 0, {0.80, 0.82, 0.85});

    // 층이 프로그램보다 훨씬 넓으면(오피스 빌딩 기준층) 필요한 만큼만 임대 구획으로 — 안쪽 벽(v1)·입구 끝(u0) 모서리에
    int hallWant = prog.hallWant;
    {
        const double Lr0 = 3.0 + (prog.lounge ? 2.8 : 0.0);
        double roomsW = 0, roomsD = 0;
        for (const auto& r : prog.rooms) { roomsW += r.w * r.count; roomsD = std::max(roomsD, r.d); }
        const double cellA = prog.hasHall ? (prog.hallUnit.w + prog.hallClear) * (prog.hallUnit.d + prog.hallClear) : 0;
        int wantForZone = hallWant;
        if (prog.hasHall && wantForZone == 0) wantForZone = std::max(4, static_cast<int>(std::lround(120.0 / cellA)));   // 홀 120 m² 어림
        const double Dz = std::min(D, 12.0);
        double need = Lr0 * Dz + roomsW * (roomsD + kCorr) + wantForZone * cellA * 1.2;
        if (prog.kitchen > 0) need /= 1.0 - std::min(prog.kitchen, 0.5);   // 주방 몫만큼 더
        if (W * D > need * 1.6 && W * D > 250) {
            const double Lz = std::min(W, std::max(need / Dz * 1.1, Lr0 + roomsW + 3.0));
            if (Lz < W - 1.0 || Dz < D - 1.0) {
                if (prog.hasHall && hallWant == 0) hallWant = wantForZone;
                const Rgb3 wc{0.93, 0.93, 0.90};
                const double zu1 = u0 + Lz, zv0 = v1 - Dz;
                // 구획 벽: 앞(v = zv0) · 옆(u = zu1) — 출입문은 앞벽 입구 쪽 끝 1.2 m
                if (Dz < D - 0.5) {
                    addBox(fp, "wall", "구획 벽", u0, zv0 - kWallT, u0 + 1.0, zv0, kWallH, 0, wc);
                    addBox(fp, "wall", "구획 벽", u0 + 2.2, zv0 - kWallT, zu1, zv0, kWallH, 0, wc);
                }
                if (Lz < W - 0.5) addBox(fp, "wall", "구획 벽", zu1, zv0 - kWallT, zu1 + kWallT, v1, kWallH, 0, wc);
                fp.texts.push_back({"임대 구획(가상) " + fmt1(Lz) + " × " + fmt1(Dz) + " m", u0, zv0 - 0.9, 0.45});
                fp.notes.push_back("층 " + std::to_string(static_cast<int>(std::lround(W * D))) + " m² 가 넓어 " +
                                   std::to_string(static_cast<int>(std::lround(Lz * Dz))) + " m² 구획만 잡았습니다");
                fp.zoned = true;
                u1 = zu1;
                v0 = zv0;
                W = u1 - u0;
                D = v1 - v0;
            }
        }
    }

    // 주방(음식점) — 입구 반대쪽 끝(u1). 넓이 A = 몫 × 사용 영역. 길이 Lk(u) = √(A/1.5) (2.6 m ~ W 의 45 %), 폭 Dk(v) = A / Lk —
    // 깊이 D 를 거의 다 쓰면(남는 게 3 m 미만) 깊이 전체로 늘리고 Lk 를 다시 맞춘다. 덜 쓰면 v0 쪽 모서리에 두고 옆은 홀로.
    // 안쪽 벽(u1)을 따라 냉장고·싱크·조리대·화구, 칸막이 쪽에 작업대, 넓으면 가운데 작업대·옆벽 냉동고·선반.
    // 칸막이: 홀 쪽(v0 끝)에 직원 문 0.9 m · 가운데에 배식구(낮은 벽 + 배식대). 방 줄(v1 쪽)과는 문이 안 겹친다
    std::string kitchenText;
    double hallEnd = u1 - 0.3;   // 홀 가구 끝(u) — 주방이 있으면 칸막이 앞 통로를 뺀다
    Rect kBlock;                 // 주방이 깊이를 다 안 쓰면(모서리) 그 자리 — 홀은 이 둘레(문·배식 통로 1 m)를 피해 깐다
    const double Wfull = W;   // 주방 넣기 전 폭(요약·넓이)
    if (prog.kitchen > 0) {
        const double frontNeed = 3.0 + 3.0;   // 계산대 + 식탁 두 줄은 남긴다
        const double A = std::min(prog.kitchen, 0.5) * W * D, Lmax = std::max(2.6, W * 0.45);
        double Lk = std::clamp(std::sqrt(A / 1.5), 2.6, Lmax);
        double Dk = std::clamp(A / Lk, std::min(D, 4.0), D);
        double roomD = 0;
        for (const auto& r : prog.rooms) roomD = std::max(roomD, r.d);
        const double sideNeed = roomD > 0 ? roomD + kCorr + 1.0 : 3.0;   // 주방 옆에 남길 깊이(방 줄 + 복도 + 통로, 없으면 식탁 한 줄)
        if (D - Dk < sideNeed) { Dk = D; Lk = std::clamp(A / D, 2.6, Lmax); }
        const bool corner = Dk < D;
        if (W - Lk < (corner ? 2.8 : frontNeed)) Lk = std::max(0.0, W - (corner ? 2.8 : frontNeed));
        if (Lk < 2.4 || D < 2.6) {
            fp.notes.push_back("폭 " + fmt1(W) + " × " + fmt1(D) + " m 로는 주방을 둘 수 없습니다(주방 깊이 2.6 m 와 그 앞 계산대·식탁 자리가 모자람) — 주방을 뺐습니다");
        } else {
            const double ku0 = u1 - Lk, ku1 = u1, kv1 = v0 + Dk;
            const Rgb3 wc{0.93, 0.93, 0.90}, steel{0.78, 0.80, 0.83};
            addBox(fp, "floor", "주방", ku0, v0, ku1, kv1, 0.03, 0, {0.82, 0.86, 0.84});
            // 칸막이(u = ku0) — 문 [v0+0.25, v0+1.15] · 배식구 [vc−0.6, vc+0.6] (깊이가 모자라면 배식구 없이)
            const double vc = v0 + Dk / 2, d0 = v0 + 0.25, d1 = d0 + kDoor;
            const bool pass = vc - 0.6 > d1 + 0.3 && vc + 0.6 < kv1 - 0.3;
            addBox(fp, "wall", "주방 칸막이", ku0, v0, ku0 + kWallT, d0, kWallH, 0, wc);
            if (pass) {
                addBox(fp, "wall", "주방 칸막이", ku0, d1, ku0 + kWallT, vc - 0.6, kWallH, 0, wc);
                addBox(fp, "wall", "배식구", ku0, vc - 0.6, ku0 + kWallT, vc + 0.6, 0.95, 0, wc);
                addBox(fp, "furn", "배식대", ku0 - 0.15, vc - 0.6, ku0 + 0.35, vc + 0.6, 1.0, 0, steel);
                addBox(fp, "wall", "주방 칸막이", ku0, vc + 0.6, ku0 + kWallT, kv1, kWallH, 0, wc);
            } else {
                addBox(fp, "wall", "주방 칸막이", ku0, d1, ku0 + kWallT, kv1, kWallH, 0, wc);
            }
            // 안쪽 벽 줄(u1 쪽, 깊이 0.75) — kv1 끝에서부터 냉장고 · 싱크 · 화구 · 조리대(남는 만큼)
            const double bd = 0.75, bu = ku1 - bd / 2;
            double y = kv1 - 0.05;
            auto back = [&](const char* name, double len, double h, Rgb3 c) {
                if (y - len < v0 + 0.05) return false;
                addFurn(fp, {name, bd, len, h, c}, bu, y - len / 2, false);
                y -= len;
                return true;
            };
            // 들어가는 만큼 — 화구 > 싱크 > 냉장고 차례로 고르고, 놓는 차례는 냉장고 · 싱크 · (조리대) · 화구 · 조리대 …
            const double L = Dk - 0.1;
            const bool hasFire = L >= 1.2, hasSink = L >= 2.4, hasFridge = L >= 3.6;
            const double fixedLen = (hasFire ? 1.2 : 0) + (hasSink ? 1.2 : 0) + (hasFridge ? 1.2 : 0);
            if (hasFridge) back("냉장고", 1.2, 1.9, {0.88, 0.90, 0.92});
            if (hasSink) back("싱크", 1.2, 0.85, {0.70, 0.76, 0.82});
            if (hasSink && L - fixedLen >= 0.9) back("조리대", std::min(1.5, L - fixedLen), 0.85, steel);   // 싱크와 화구 사이
            if (hasFire) back("화구", 1.2, 0.85, {0.26, 0.26, 0.28});
            while (y - (v0 + 0.05) >= 0.9) back("조리대", std::min(1.5, y - (v0 + 0.05)), 0.85, steel);
            // 칸막이 쪽 작업대(깊이 0.6) — 문 자리·배식대 자리는 비운다. 통로 1 m 이상일 때만
            const double fd = 0.6, fu = ku0 + kWallT + fd / 2;
            if (Lk - bd - (fu + fd / 2 - ku0) >= 1.0) {
                auto front = [&](double a, double b) {
                    if (b - a >= 0.9) addFurn(fp, {"작업대", fd, b - a, 0.85, steel}, fu, (a + b) / 2, false);
                };
                const double s0 = d1 + 0.3;
                if (pass) { front(s0, vc - 0.7); front(vc + 0.7, kv1 - 0.05); }
                else front(s0, kv1 - 0.05);
            }
            // 넓은 주방 — 가운데 작업대(0.9 m, 양옆 통로 1 m)
            const double midU0 = fu + fd / 2 + 1.0, midU1 = ku1 - bd - 1.0;
            if (midU1 - midU0 >= 0.9 && Dk >= 4.0) {
                const double len = std::min(2.4, Dk - 2.4);
                addFurn(fp, {"작업대", 0.9, len, 0.85, steel}, (midU0 + midU1) / 2, vc, false);
            }
            // 긴 주방 — 옆벽(v0 · kv1)에 냉동고·선반(깊이 0.6). 문 둘레(칸막이에서 1.3 m)와 안쪽 벽 줄 앞은 비운다
            if (Lk >= 4.0 && Dk >= 5.6) {
                const double s0 = ku0 + 1.3, s1 = ku1 - bd - 0.1, sd = 0.6;
                if (s1 - s0 >= 1.0) {
                    double a = s0;
                    if (s1 - a >= 1.2 + 0.9) {   // v0 벽: 냉동고 + 선반
                        addFurn(fp, {"냉동고", 1.2, sd, 1.9, {0.84, 0.88, 0.94}}, a + 0.6, v0 + 0.05 + sd / 2, false);
                        a += 1.2;
                    }
                    for (double b = a; s1 - b >= 0.9; b += 1.8)
                        addFurn(fp, {"선반", std::min(1.8, s1 - b), sd, 1.8, steel}, b + std::min(1.8, s1 - b) / 2, v0 + 0.05 + sd / 2, false);
                    for (double b = s0; s1 - b >= 0.9; b += 1.8)   // kv1 벽: 선반
                        addFurn(fp, {"선반", std::min(1.8, s1 - b), sd, 1.8, steel}, b + std::min(1.8, s1 - b) / 2, kv1 - 0.05 - sd / 2, false);
                }
            }
            if (corner) {   // 옆 칸막이(v = kv1) — 홀 쪽
                addBox(fp, "wall", "주방 칸막이", ku0, kv1, ku1, kv1 + kWallT, kWallH, 0, wc);
                kBlock = {1, ku0 - 1.0, v0, u1, kv1 + 1.0};
            }
            fp.texts.push_back({"주방 " + fmt1(Lk) + " × " + fmt1(Dk) + " m", ku0 + 0.3, v0 + 0.45 + kDoor + 0.3, 0.35});
            fp.kitchenArea = Lk * Dk;
            kitchenText = "주방 " + std::to_string(static_cast<int>(std::lround(Lk * Dk))) + " m²";
            if (!corner) {
                u1 = ku0;   // 방 줄·홀은 칸막이 앞까지
                hallEnd = ku0 - 1.0;   // 칸막이 앞 1 m 는 배식·직원 문 통로로 비운다
                W = u1 - u0;
            }
        }
    }

    // 리셉션(+ 라운지) — 입구 쪽 끝
    double Lr = 3.0 + (prog.lounge ? 2.8 : 0.0);
    Lr = std::min(Lr, W * (prog.lounge ? 0.45 : 0.3));
    {
        const Furn& c = prog.counter;
        const bool along = D >= c.w + 1.2;   // 카운터 긴 변을 깊이 방향으로
        const double cu = u0 + std::min(1.9, Lr * 0.6);
        addFurn(fp, c, cu, v0 + D / 2, along);
        fp.texts.push_back({prog.front, u0 + std::min(1.9, Lr * 0.6) - 1.0, v0 + D / 2, 0.35});
        if (prog.lounge && Lr > 4.5) {
            const Furn sofa{"소파", 2.0, 0.85, 0.8, {0.42, 0.55, 0.70}}, table{"티 테이블", 1.0, 0.5, 0.45, {0.80, 0.70, 0.55}};
            const double lu = u0 + 3.0 + (Lr - 3.0) / 2;
            addFurn(fp, sofa, lu, v0 + 0.5, false);
            addFurn(fp, table, lu, v0 + 1.6, false);
            if (D >= 5.0) {
                addFurn(fp, sofa, lu, v1 - 0.5, false);
                addFurn(fp, table, lu, v1 - 1.6, false);
            }
            fp.texts.push_back({"라운지", lu - 0.6, v0 + D / 2 + 1.0, 0.35});
        } else if (prog.lounge) {
            fp.notes.push_back("폭이 모자라 라운지를 뺐습니다");
        }
    }
    // 입구(가정) — 구획이면 구획 앞벽의 문 틈, 아니면 입구 쪽 끝 벽 가운데. 실제 입구는 모른다
    {
        const Rgb3 mag{0.84, 0.07, 0.49};
        if (fp.zoned) {
            addBox(fp, "furn", "입구(가정)", u0 + 1.0, v0 - 0.15, u0 + 2.2, v0 - 0.05, 0.05, 0, mag);
            fp.texts.push_back({"입구(가정)", u0 + 1.0, v0 - 0.55, 0.3});
        } else {
            const double vc = v0 + D / 2;
            addBox(fp, "furn", "입구(가정)", u0 - 0.15, vc - 0.9, u0 - 0.05, vc + 0.9, 0.05, 0, mag);
            fp.texts.push_back({"입구(가정)", u0 + 0.1, vc - 1.3, 0.3});
        }
    }
    const double zoneU0 = u0 + Lr;

    // 방 줄 — 안쪽 벽(v1)을 따라 u1 끝에서부터
    std::vector<RoomSpec> list;
    for (const auto& r : prog.rooms)
        for (int k = 0; k < r.count; ++k) list.push_back(r);
    double rowD = 0;
    for (const auto& r : list) rowD = std::max(rowD, r.d);
    if (!list.empty() && D - kCorr < 2.4) {
        fp.notes.push_back("깊이 " + fmt1(D) + " m 로는 방을 둘 수 없습니다(방 2.4 m + 복도 1.2 m 필요) — 방을 뺐습니다");
        list.clear();
    }
    // 방 앞에 홀이 2 m 도 안 남으면: 방을 줄여 2 m 를 남기거나(방 2.4 m 이상일 때), 안 되면 방이 깊이를 다 쓴다(홀은 방 줄 옆으로)
    if (!list.empty() && D - kCorr - rowD < 2.0) {
        const double shrunk = D - kCorr - 2.0;
        rowD = shrunk >= 2.4 ? shrunk : std::min(rowD, D - kCorr);
    }
    double x = u1;
    std::map<std::string, int> roomNo, roomPlaced, roomWanted;
    for (const auto& r : list) roomWanted[r.label] += 1;
    for (const auto& r : list) {
        if (x - r.w < zoneU0 + 0.5) break;
        const double a = x - r.w, b = x, rv0 = v1 - rowD;
        const int no = ++roomNo[r.label];
        roomPlaced[r.label] += 1;
        const bool locker = r.style == "locker";
        addBox(fp, "floor", r.label, a, rv0, b, v1, 0.03, 0, locker ? Rgb3{0.86, 0.90, 0.92} : Rgb3{0.90, 0.86, 0.95});
        // 벽: 앞(문 틈 0.9 m, 오른쪽 끝 가까이) · 왼쪽 옆(오른쪽은 앞 방의 왼벽이거나 건물 벽)
        const Rgb3 wc{0.93, 0.93, 0.90};
        const double door1 = b - 0.25, door0 = door1 - kDoor;
        addBox(fp, "wall", "칸막이", a, rv0, door0, rv0 + kWallT, kWallH, 0, wc);
        addBox(fp, "wall", "칸막이", door1, rv0, b, rv0 + kWallT, kWallH, 0, wc);
        addBox(fp, "wall", "칸막이", a, rv0, a + kWallT, v1, kWallH, 0, wc);
        const double cu = (a + b) / 2;
        if (r.style == "bed") {
            const Furn bed{"베드", 0.7, 1.9, 0.75, {0.97, 0.95, 0.92}}, dev{"관리 기기", 0.5, 0.5, 1.2, {0.55, 0.60, 0.68}}, stool{"스툴", 0.4, 0.4, 0.5, {0.5, 0.5, 0.5}};
            const double bv = std::max(rv0 + 0.2 + 0.95, v1 - 0.15 - 0.95);
            addFurn(fp, bed, cu, bv, false);
            addFurn(fp, dev, a + 0.4, v1 - 0.4, false);
            addFurn(fp, stool, cu + 0.75, bv - 0.3, false);
        } else if (r.style == "table") {
            const bool big = r.w >= 3.6;
            const Furn t{big ? "회의 테이블" : "테이블", big ? 2.4 : 1.2, big ? 1.0 : 0.8, 0.73, {0.80, 0.70, 0.55}};
            const Furn ch{"의자", 0.45, 0.45, 0.85, {0.35, 0.35, 0.38}};
            const double tv = (rv0 + v1) / 2 + 0.1;
            addFurn(fp, t, cu, tv, false);
            const int per = big ? 3 : 1;
            for (int s = 0; s < per; ++s) {
                const double off = per == 1 ? 0.0 : (s - 1) * 0.8;
                addFurn(fp, ch, cu + off, tv - t.d / 2 - 0.35, false);
                addFurn(fp, ch, cu + off, tv + t.d / 2 + 0.35, false);
            }
        } else if (locker) {
            const Furn lk{"락커", r.w - 0.3, 0.45, 1.8, {0.62, 0.68, 0.74}}, bench{"벤치", 1.2, 0.35, 0.45, {0.75, 0.62, 0.45}};
            addFurn(fp, lk, cu + 0.05, v1 - 0.3, false);
            addFurn(fp, bench, cu, (rv0 + v1) / 2 - 0.2, false);
        }
        fp.texts.push_back({r.label + (roomWanted[r.label] > 1 ? " " + std::to_string(no) : std::string()), a + 0.25, rv0 + 0.45, 0.3});
        x = a;
    }
    for (const auto& [label, want] : roomWanted)
        if (roomPlaced[label] < want)
            fp.notes.push_back(label + " " + std::to_string(want) + "개 중 " + std::to_string(roomPlaced[label]) + "개만 들어갑니다(폭 " + fmt1(W) + " m)");
    const bool anyRoom = x < u1;

    // 홀 — 복도 앞 줄 + 방 줄이 안 닿은 곳
    std::string hallText;
    if (prog.hasHall) {
        std::vector<Rect> areas;
        // 음식점(구획·라운지 아님) — 입구 쪽 띠를 통째로 비우지 않고 계산대 둘레만 비운다(아래 cutAround). 다른 업종은 예전 그대로
        const bool openFront = prog.kitchen > 0 && !prog.lounge && !fp.zoned;
        const double hu0 = openFront ? u0 + 0.3 : zoneU0 + 0.4;
        if (anyRoom) {
            areas.push_back({0, hu0, v0 + 0.3, hallEnd, v1 - rowD - kCorr});
            if (x - hu0 > 1.0) areas.push_back({0, hu0, v1 - rowD - kCorr, x - 0.4, v1 - 0.3});
        } else {
            areas.push_back({0, hu0, v0 + 0.3, hallEnd, v1 - 0.3});
        }
        // 주방 먼저 빼고(모서리 주방 + 문·배식 통로) 계산대 둘레를 뺀다 — 거꾸로 하면 계산대 옆 띠가 띄움에 먹혀 버려진다
        if (kBlock.area > 0) areas = cutAround(areas, kBlock, prog.hallClear);
        if (openFront) {   // 입구·계산대 둘레(계산대 구역 깊이 × 가운데 ±2.2 m)
            const double vcF = v0 + D / 2;
            areas = cutAround(areas, {1, u0, vcF - 2.2, zoneU0 + 0.4, vcF + 2.2}, prog.hallClear);
        }
        if (areas.empty()) areas.push_back({0, hu0, v0, hu0, v0});
        int left = hallWant;
        for (const auto& a : areas) {
            const int n = packGrid(fp, a, prog.hallUnit, prog.hallClear, hallWant > 0 ? left : 0, prog.hallDir);
            fp.hallPlaced += n;
            if (hallWant > 0) { left -= n; if (left <= 0) break; }
        }
        if (hallWant > 0 && fp.hallPlaced < hallWant)
            fp.notes.push_back(prog.hallUnit.name + " " + std::to_string(hallWant) + "개 중 " + std::to_string(fp.hallPlaced) + "개만 들어갑니다");
        const Rect& a0 = areas.front();
        hallText = prog.hallUnit.name + " " + std::to_string(fp.hallPlaced) + (prog.hallUnit.name == "리포머" || prog.hallUnit.name == "운동기구" ? "대" : "개");
        if (a0.v1 > a0.v0) fp.texts.push_back({"홀 · " + hallText, a0.u0, a0.v0 + 0.15, 0.35});
    }

    // 요약
    std::string s = std::string(fp.zoned ? "구획 " : "사용 가능 ") + fmt1(Wfull) + " × " + fmt1(D) + " m (" +
                    std::to_string(static_cast<int>(std::lround(Wfull * D))) + " m²) · " + prog.front;
    if (prog.lounge && Lr > 4.5) s += " · 라운지";
    if (!hallText.empty()) s += " · " + hallText;
    for (const auto& [label, n] : roomPlaced) if (n > 0) s += " · " + label + " " + std::to_string(n);
    if (!kitchenText.empty()) s += " · " + kitchenText;
    fp.summary = s;
    fp.usableArea = Wfull * D;
    for (const auto& r : prog.rooms) {
        const auto it = roomPlaced.find(r.label);
        if (std::none_of(fp.roomsPlaced.begin(), fp.roomsPlaced.end(), [&](const auto& e) { return e.first == r.label; }))
            fp.roomsPlaced.push_back({r.label, it == roomPlaced.end() ? 0 : it->second});
    }
    for (const auto& n : prog.notes) fp.notes.push_back(n);
    if (!prog.theme.empty()) applyTheme(fp, prog.theme);
    {   // 기준 모양 → 고른 방향(입구 쪽·방 줄 쪽)
        auto place = [&](double& u, double& v) {
            const double pu = u - cu, pv = v - cv;
            double au = pu, av = pv;
            switch (entry) {
                case 0: au = pu; av = flip ? -pv : pv; break;
                case 1: au = -pu; av = flip ? pv : -pv; break;
                case 2: av = pu; au = flip ? pv : -pv; break;
                default: av = -pu; au = flip ? -pv : pv; break;
            }
            u = cu + au;
            v = cv + av;
        };
        if (entry != 0 || flip) {
            for (auto& b : fp.boxes) { place(b.u, b.v); if (quarter) std::swap(b.w, b.d); }
            for (auto& t : fp.texts) place(t.u, t.v);
        }
    }
    {   // 가구 열쇠 — 이름마다 놓은 차례(같은 가게 글·값이면 같은 가구에 같은 열쇠)
        std::map<std::string, int> no;
        for (auto& b : fp.boxes)
            if (b.cat == "furn" && b.label != "입구(가정)") b.key = b.label + "#" + std::to_string(++no[b.label]);
    }
    fp.ok = true;
    return fp;
}

// ── 손으로 고친 가구(고정) · 맞추기 ─────────────────────────────────────────

mj::Value pinsToJson(const Pins& pins) {
    mj::Value o = mj::Value::object();
    auto r3 = [](double x) { return mj::Value::of(std::round(x * 1000.0) / 1000.0); };
    for (const auto& [key, p] : pins) {
        mj::Value e = mj::Value::object();
        if (p.removed) e.set("removed", mj::Value::flag(true));
        else {
            mj::Value at = mj::Value::array();
            at.a = {r3(p.u), r3(p.v), r3(p.w), r3(p.d)};
            e.set("at", std::move(at));
        }
        if (p.extra) {
            e.set("extra", mj::Value::flag(true));
            e.set("label", mj::Value::of(p.label));
            e.set("h", r3(p.h));
            mj::Value c = mj::Value::array();
            c.a = {r3(p.color.r), r3(p.color.g), r3(p.color.b)};
            e.set("c", std::move(c));
        }
        o.set(key, std::move(e));
    }
    return o;
}

Pins pinsFromJson(const mj::Value& v) {
    Pins out;
    if (v.kind != mj::Value::Object) return out;
    for (const auto& [key, e] : v.o) {
        if (e.kind != mj::Value::Object || key.empty()) continue;
        Pin p;
        p.removed = e.get("removed") && e.get("removed")->kind == mj::Value::Bool && e.get("removed")->b;
        const auto& at = e.arr("at");
        if (!p.removed) {
            if (at.size() < 4) continue;
            p.u = at[0].n; p.v = at[1].n; p.w = at[2].n; p.d = at[3].n;
            if (!(p.w > 0.01 && p.d > 0.01) || !std::isfinite(p.u + p.v)) continue;
        }
        p.extra = e.get("extra") && e.get("extra")->kind == mj::Value::Bool && e.get("extra")->b;
        if (p.extra) {
            p.label = e.str("label", "가구");
            p.h = std::clamp(e.num("h", 0.75), 0.05, 3.0);
            const auto& c = e.arr("c");
            if (c.size() >= 3) p.color = {c[0].n, c[1].n, c[2].n};
        }
        out[key] = p;
    }
    return out;
}

namespace {

constexpr double kGrid = 0.1;      // 놓은 가구를 맞추는 격자(m)
constexpr double kStick = 0.3;     // 벽에서 이만큼 안이면 붙인다(m)
constexpr double kSearch = 4.0;    // 겹치면 빈 곳을 찾는 반경(m)
constexpr double kEps = 1e-4;

struct R2 { double u0, v0, u1, v1; };
R2 rectOf(const PlanBox& b) { return {b.u - b.w / 2, b.v - b.d / 2, b.u + b.w / 2, b.v + b.d / 2}; }
bool hits(const R2& a, const R2& b, double gap) {
    return a.u0 < b.u1 + gap - kEps && b.u0 < a.u1 + gap - kEps && a.v0 < b.v1 + gap - kEps && b.v0 < a.v1 + gap - kEps;
}
bool isObstacle(const PlanBox& o) { return o.cat == "wall" || (o.cat == "furn" && o.h >= 0.1 && o.label != "입구(가정)"); }
bool insideArea(const FloorPlan& fp, const R2& r) {
    return r.u0 >= fp.u0 - kEps && r.u1 <= fp.u1 + kEps && r.v0 >= fp.v0 - kEps && r.v1 <= fp.v1 + kEps;
}
// 방 바닥(사용 가능 영역 말고 floor 상자) 중 가운데가 든 것 — 없으면 -1(홀·복도)
int regionOf(const FloorPlan& fp, double u, double v) {
    for (std::size_t i = 0; i < fp.boxes.size(); ++i) {
        const PlanBox& f = fp.boxes[i];
        if (f.cat != "floor" || f.label == "사용 가능 영역") continue;
        const R2 r = rectOf(f);
        if (u > r.u0 && u < r.u1 && v > r.v0 && v < r.v1) return static_cast<int>(i);
    }
    return -1;
}
// b 를 (u, v) 에 놓을 수 있나 — skip(b, o) 가 참인 상자는 장애물에서 뺀다
template <class Skip>
bool freeAt(const FloorPlan& fp, const PlanBox& b, double u, double v, double gap, Skip skip) {
    PlanBox t = b;
    t.u = u; t.v = v;
    const R2 r = rectOf(t);
    if (!insideArea(fp, r)) return false;
    for (const PlanBox& o : fp.boxes) {
        if (&o == &b || !isObstacle(o) || skip(o)) continue;
        if (hits(r, rectOf(o), o.cat == "wall" ? 0.0 : gap)) return false;
    }
    return true;
}
// 가까운 빈 곳 — 격자 칸을 거리 차례로. sameRegion = 그 구역(방·홀) 안에서만
template <class Skip>
bool nearestFree(const FloorPlan& fp, PlanBox& b, double gap, bool sameRegion, Skip skip) {
    const int n = static_cast<int>(std::lround(kSearch / kGrid));
    const int region = sameRegion ? regionOf(fp, b.u, b.v) : -2;
    double best = 1e300, bu = b.u, bv = b.v;
    for (int j = -n; j <= n; ++j)
        for (int i = -n; i <= n; ++i) {
            const double d2 = static_cast<double>(i * i + j * j);
            if (d2 >= best || d2 > static_cast<double>(n * n)) continue;
            const double u = b.u + i * kGrid, v = b.v + j * kGrid;
            if (region != -2 && regionOf(fp, u, v) != region) continue;
            if (!freeAt(fp, b, u, v, gap, skip)) continue;
            best = d2; bu = u; bv = v;
        }
    if (best >= 1e300) return false;
    b.u = bu; b.v = bv;
    return true;
}
// 벽 면들 — 사방(0 = u 작은 쪽 … 3 = v 큰 쪽)마다 b 가 마주 보는 가장 가까운 면의 거리(벽이 b 의 옆 폭과 겹칠 때만)
void wallGaps(const FloorPlan& fp, const PlanBox& b, double gapOut[4], double faceOut[4]) {
    const R2 r = rectOf(b);
    gapOut[0] = r.u0 - fp.u0; faceOut[0] = fp.u0;
    gapOut[1] = fp.u1 - r.u1; faceOut[1] = fp.u1;
    gapOut[2] = r.v0 - fp.v0; faceOut[2] = fp.v0;
    gapOut[3] = fp.v1 - r.v1; faceOut[3] = fp.v1;
    for (const PlanBox& o : fp.boxes) {
        if (o.cat != "wall") continue;
        const R2 w = rectOf(o);
        const bool spanV = w.v0 < r.v1 - kEps && r.v0 < w.v1 - kEps, spanU = w.u0 < r.u1 - kEps && r.u0 < w.u1 - kEps;
        if (spanV && w.u1 <= r.u0 + kEps && r.u0 - w.u1 < gapOut[0]) { gapOut[0] = r.u0 - w.u1; faceOut[0] = w.u1; }
        if (spanV && w.u0 >= r.u1 - kEps && w.u0 - r.u1 < gapOut[1]) { gapOut[1] = w.u0 - r.u1; faceOut[1] = w.u0; }
        if (spanU && w.v1 <= r.v0 + kEps && r.v0 - w.v1 < gapOut[2]) { gapOut[2] = r.v0 - w.v1; faceOut[2] = w.v1; }
        if (spanU && w.v0 >= r.v1 - kEps && w.v0 - r.v1 < gapOut[3]) { gapOut[3] = w.v0 - r.v1; faceOut[3] = w.v0; }
    }
}
void stickTo(PlanBox& b, int side, double face) {
    if (side == 0) b.u = face + b.w / 2;
    else if (side == 1) b.u = face - b.w / 2;
    else if (side == 2) b.v = face + b.d / 2;
    else b.v = face - b.d / 2;
}

}  // namespace

SnapResult snapPlace(const FloorPlan& fp, PlanBox& b, double gap) {
    SnapResult res;
    b.u = std::round(b.u / kGrid) * kGrid;
    b.v = std::round(b.v / kGrid) * kGrid;
    // 영역 안으로
    b.u = std::clamp(b.u, fp.u0 + b.w / 2, std::max(fp.u0 + b.w / 2, fp.u1 - b.w / 2));
    b.v = std::clamp(b.v, fp.v0 + b.d / 2, std::max(fp.v0 + b.d / 2, fp.v1 - b.d / 2));
    // 벽 붙이기 — u 쪽·v 쪽 따로 가장 가까운 면 하나씩
    double g[4], f[4];
    wallGaps(fp, b, g, f);
    for (int axis = 0; axis < 2; ++axis) {
        const int s0 = axis * 2, s1 = s0 + 1;
        const int s = g[s0] <= g[s1] ? s0 : s1;
        if (g[s] > -kEps && g[s] < kStick) { stickTo(b, s, f[s]); res.wall = true; }
    }
    const auto self = [&](const PlanBox& o) { return !b.key.empty() && o.key == b.key; };
    if (freeAt(fp, b, b.u, b.v, gap, self)) { res.ok = true; return res; }
    const double u = b.u, v = b.v;
    res.ok = nearestFree(fp, b, gap, false, self);
    res.shifted = res.ok && (std::fabs(b.u - u) > kEps || std::fabs(b.v - v) > kEps);
    return res;
}

bool pushToWall(const FloorPlan& fp, PlanBox& b) {
    double g[4], f[4];
    wallGaps(fp, b, g, f);
    int best = -1;
    for (int s = 0; s < 4; ++s) if (g[s] > -kEps && (best < 0 || g[s] < g[best])) best = s;
    if (best < 0) return false;
    stickTo(b, best, f[best]);
    return true;
}

void applyPins(FloorPlan& fp, const Pins& pins, const std::string& hallName) {
    if (pins.empty()) return;
    auto countHall = [&] {
        int n = 0;
        for (const auto& b : fp.boxes) if (b.cat == "furn" && b.label == hallName) ++n;
        return n;
    };
    const int hallBefore = countHall();
    int pinnedN = 0, removedN = 0, movedN = 0, droppedN = 0, stuckN = 0;
    // 1) 고정 자리로 · 빼기
    for (auto& b : fp.boxes) {
        if (b.key.empty()) continue;
        const auto it = pins.find(b.key);
        if (it == pins.end()) continue;
        const Pin& p = it->second;
        if (p.removed) { b.cat = "gone"; ++removedN; continue; }
        b.u = p.u; b.v = p.v;
        const bool same = std::fabs(b.w - p.w) < 1e-3 && std::fabs(b.d - p.d) < 1e-3;
        const bool swapped = std::fabs(b.w - p.d) < 1e-3 && std::fabs(b.d - p.w) < 1e-3;
        if (!same && (swapped || ((p.w > p.d) != (b.w > b.d)))) std::swap(b.w, b.d);
        b.pinned = true;
        ++pinnedN;
    }
    // 2) 복제한 가구
    for (const auto& [key, p] : pins) {
        if (!p.extra || p.removed) continue;
        PlanBox b;
        b.cat = "furn";
        b.label = p.label;
        b.key = key;
        b.u = p.u; b.v = p.v; b.w = p.w; b.d = p.d; b.h = p.h;
        b.color = p.color;
        b.pinned = true;
        fp.boxes.push_back(std::move(b));
        ++pinnedN;
    }
    fp.boxes.erase(std::remove_if(fp.boxes.begin(), fp.boxes.end(), [](const PlanBox& b) { return b.cat == "gone"; }), fp.boxes.end());
    // 3) 고정 가구가 (바뀐) 벽·앞서 놓은 고정 가구에 걸리면 가까운 빈 곳으로 — 고정 아닌 가구는 아직 장애물이 아니다
    for (std::size_t i = 0; i < fp.boxes.size(); ++i) {
        PlanBox& b = fp.boxes[i];
        if (!b.pinned) continue;
        const auto skip = [&](const PlanBox& o) { return !o.pinned || &o >= &b; };
        if (freeAt(fp, b, b.u, b.v, 0.0, skip)) continue;
        if (nearestFree(fp, b, 0.0, false, skip)) ++stuckN;
    }
    // 4) 고정 가구와 겹치는(0.3 m 안) 다른 가구 — 같은 구역의 가까운 빈 곳으로, 없으면 뺀다
    constexpr double kAside = 0.3;
    for (auto& b : fp.boxes) {
        if (b.pinned || b.cat != "furn" || b.key.empty()) continue;
        bool clash = false;
        for (const auto& o : fp.boxes)
            if (o.pinned && hits(rectOf(b), rectOf(o), kAside)) { clash = true; break; }
        if (!clash) continue;
        const auto skip = [&](const PlanBox& o) { return o.cat == "gone"; };
        if (nearestFree(fp, b, kAside, true, skip)) ++movedN;
        else { b.cat = "gone"; ++droppedN; }
    }
    fp.boxes.erase(std::remove_if(fp.boxes.begin(), fp.boxes.end(), [](const PlanBox& b) { return b.cat == "gone"; }), fp.boxes.end());
    // 5) 홀 가구 개수가 바뀌었으면 요약·글을 고쳐 쓴다
    const int hallAfter = countHall();
    if (!hallName.empty() && hallAfter != hallBefore) {
        fp.hallPlaced = hallAfter;
        const std::string from = hallName + " " + std::to_string(hallBefore), to = hallName + " " + std::to_string(hallAfter);
        auto fix = [&](std::string& t) { if (const auto at = t.find(from); at != std::string::npos) t.replace(at, from.size(), to); };
        fix(fp.summary);
        for (auto& t : fp.texts) fix(t.text);
    }
    std::string n = "손으로 고정한 가구 " + std::to_string(pinnedN) + "개";
    if (removedN) n += " · 뺀 가구 " + std::to_string(removedN) + "개";
    if (movedN) n += " · 고정 가구에 비켜 옮긴 가구 " + std::to_string(movedN) + "개";
    if (droppedN) n += " · 자리가 없어 뺀 가구 " + std::to_string(droppedN) + "개";
    if (stuckN) n += " · 바뀐 벽에 걸려 옮긴 고정 가구 " + std::to_string(stuckN) + "개";
    fp.notes.push_back(n + " (고정 풀기: 가구 우클릭 → 원래 자리로 · 패널 → 고정 모두 풀기)");
}

std::vector<std::pair<std::string, std::string>> themeOptions() {
    return {{"", "기본"}, {"light", "밝은 원목"}, {"dark", "짙은 원목"}, {"white", "화이트"}, {"concrete", "콘크리트"}};
}

void applyTheme(FloorPlan& fp, const std::string& theme) {
    Rgb3 floor, wall;
    if (theme == "light") { floor = {0.86, 0.74, 0.56}; wall = {0.95, 0.93, 0.88}; }
    else if (theme == "dark") { floor = {0.50, 0.35, 0.22}; wall = {0.90, 0.87, 0.82}; }
    else if (theme == "white") { floor = {0.94, 0.94, 0.93}; wall = {0.99, 0.99, 0.99}; }
    else if (theme == "concrete") { floor = {0.60, 0.61, 0.62}; wall = {0.78, 0.78, 0.77}; }
    else return;
    for (auto& b : fp.boxes) {
        if (b.cat == "wall") b.color = wall;
        else if (b.cat == "floor") {
            if (b.label == "사용 가능 영역") b.color = floor;
            else b.color = {(floor.r + b.color.r) / 2, (floor.g + b.color.g) / 2, (floor.b + b.color.b) / 2};   // 방 바닥은 본디 빛을 반쯤 남긴다
        }
    }
}

std::vector<PlanBox> chairsOf(const FloorPlan& fp, const PlanBox& t) {
    std::vector<PlanBox> out;
    if (t.cat != "furn") return out;
    const std::size_t in = t.label.find("인 ");
    if (in == std::string::npos || in == 0 || in > 2) return out;
    for (std::size_t i = 0; i < in; ++i) if (t.label[i] < '0' || t.label[i] > '9') return out;
    if (t.label.find("식탁") == std::string::npos && t.label.find("테이블") == std::string::npos) return out;
    const int n = std::atoi(t.label.c_str());
    if (n < 1 || n > 12) return out;
    constexpr double cw = 0.42, seatH = 0.45, backH = 0.85, backT = 0.05, reachOut = 0.36, minOut = 0.15;
    const R2 r = rectOf(t);
    // 변 side(0 u-, 1 u+, 2 v-, 3 v+) 에서 바깥으로 쓸 수 있는 거리 — a0..a1 = 의자 폭 범위
    auto room = [&](int side, double a0, double a1) {
        const bool alongV = side < 2;
        double best = side == 0 ? r.u0 - fp.u0 : side == 1 ? fp.u1 - r.u1 : side == 2 ? r.v0 - fp.v0 : fp.v1 - r.v1;
        for (const auto& o : fp.boxes) {
            if (&o == &t || !isObstacle(o) || (!t.key.empty() && o.key == t.key)) continue;
            const R2 q = rectOf(o);
            if ((alongV ? q.v1 : q.u1) <= a0 || (alongV ? q.v0 : q.u0) >= a1) continue;
            const double gap = side == 0 ? r.u0 - q.u1 : side == 1 ? q.u0 - r.u1 : side == 2 ? r.v0 - q.v1 : q.v0 - r.v1;
            if (gap < -0.01) continue;   // 반대쪽이거나 겹친 것
            best = std::min(best, o.label == t.label ? gap / 2 : gap);   // 옆 식탁도 의자가 있으니 반씩
        }
        return best;
    };
    auto chair = [&](int side, double at) {
        const double ext = std::min(reachOut, room(side, at - cw / 2, at + cw / 2) - 0.02);
        if (ext < minOut) return;
        // 바깥 끝에서 안으로 cw — 나머지는 식탁 밑
        const double edge = side == 0 ? r.u0 : side == 1 ? r.u1 : side == 2 ? r.v0 : r.v1, s = side % 2 ? 1.0 : -1.0;
        const double tip = edge + s * ext, root = tip - s * cw, back = tip - s * backT;
        auto add = [&](double x0, double x1, double z0, double h) {
            PlanBox b;
            b.cat = "chair";
            b.label = "의자";
            const double mid = 0.5 * (x0 + x1), len = std::fabs(x1 - x0);
            b.u = side < 2 ? mid : at; b.v = side < 2 ? at : mid;
            b.w = side < 2 ? len : cw; b.d = side < 2 ? cw : len;
            b.z0 = z0; b.h = h; b.color = t.color;
            out.push_back(std::move(b));
        };
        add(root, tip, 0, seatH);
        add(back, tip, seatH, backH - seatH);
    };
    const bool square = std::fabs(t.w - t.d) < 0.15 * std::max(t.w, t.d);
    if (square && n == 4) {
        for (int s = 0; s < 4; ++s) chair(s, s < 2 ? t.v : t.u);
        return out;
    }
    const bool longU = t.w >= t.d;
    const double L = longU ? t.w : t.d, c = longU ? t.u : t.v;
    for (int k = 0; k < 2; ++k) {
        const int per = std::min(k ? n / 2 : n - n / 2, std::max(1, static_cast<int>(L / (cw + 0.05))));
        for (int i = 0; i < per; ++i) chair((longU ? 2 : 0) + k, c - L / 2 + L * (i + 0.5) / per);
    }
    return out;
}

bool hasChairs(const FloorPlan& fp) {
    for (const auto& b : fp.boxes) if (!chairsOf(fp, b).empty()) return true;
    return false;
}

// 통로 검사 — 사용 영역을 5 cm 격자로 칠하고, 사람 폭(지나갈 너비의 반)만큼 벽·가구를 부풀려 막은 뒤 입구에서 너비 우선으로 퍼진다.
// 가구 둘레(부풀린 테두리 바로 바깥 15 cm)에 닿는 칸이 하나도 없으면 그 너비로는 갈 수 없는 가구.
// 60 cm(벽·가구 모두) → 막힘 · 80 cm(가구 사이 — 벽·문은 60 cm 그대로, 방 문 0.9 m 를 좁다고 하지 않게) → 좁음
AisleResult checkAisles(const FloorPlan& fp, const std::string& hallName) {
    AisleResult out;
    constexpr double g = 0.05;
    const double W = fp.u1 - fp.u0, D = fp.v1 - fp.v0;
    if (W <= 0.5 || D <= 0.5) return out;
    const int nu = static_cast<int>(std::ceil(W / g)), nv = static_cast<int>(std::ceil(D / g));
    if (static_cast<long long>(nu) * nv > 4000000) return out;   // 아주 넓은 구획은 건너뛴다
    std::vector<R2> walls, furn;
    std::vector<const PlanBox*> furnBox;
    R2 entry{0, 0, 0, 0};
    bool hasEntry = false;
    for (const auto& b : fp.boxes) {
        if (b.cat == "furn" && b.label == "입구(가정)") { entry = rectOf(b); hasEntry = true; continue; }
        if (!isObstacle(b)) continue;
        if (b.cat == "wall") walls.push_back(rectOf(b));
        else { furn.push_back(rectOf(b)); furnBox.push_back(&b); }
    }
    auto dist = [](const R2& r, double u, double v) {
        const double du = std::max({r.u0 - u, 0.0, u - r.u1}), dv = std::max({r.v0 - v, 0.0, v - r.v1});
        return std::hypot(du, dv);
    };
    auto pass = [&](double rWall, double rFurn, std::vector<char>& reach) {
        std::vector<char> blocked(static_cast<std::size_t>(nu) * nv, 0);
        auto cu = [&](int i) { return fp.u0 + (i + 0.5) * g; };
        auto cvv = [&](int j) { return fp.v0 + (j + 0.5) * g; };
        auto paint = [&](const R2& r, double rad) {
            const int i0 = std::max(0, static_cast<int>(std::floor((r.u0 - rad - fp.u0) / g))), i1 = std::min(nu - 1, static_cast<int>(std::ceil((r.u1 + rad - fp.u0) / g)));
            const int j0 = std::max(0, static_cast<int>(std::floor((r.v0 - rad - fp.v0) / g))), j1 = std::min(nv - 1, static_cast<int>(std::ceil((r.v1 + rad - fp.v0) / g)));
            for (int j = j0; j <= j1; ++j)
                for (int i = i0; i <= i1; ++i)
                    if (dist(r, cu(i), cvv(j)) < rad) blocked[static_cast<std::size_t>(j) * nu + i] = 1;
        };
        for (int j = 0; j < nv; ++j)
            for (int i = 0; i < nu; ++i) {
                const double u = cu(i), v = cvv(j);
                if (u - fp.u0 < rWall || fp.u1 - u < rWall || v - fp.v0 < rWall || fp.v1 - v < rWall) blocked[static_cast<std::size_t>(j) * nu + i] = 1;
            }
        for (const auto& r : walls) paint(r, rWall);
        for (const auto& r : furn) paint(r, rFurn);
        // 출발 — 입구 표시(없으면 u0 끝 가운데)에서 가장 가까운 빈 칸(2 m 안)
        const double su = hasEntry ? 0.5 * (entry.u0 + entry.u1) : fp.u0, sv = hasEntry ? 0.5 * (entry.v0 + entry.v1) : 0.5 * (fp.v0 + fp.v1);
        int start = -1;
        double bestD = 2.0;
        for (int j = 0; j < nv; ++j)
            for (int i = 0; i < nu; ++i) {
                if (blocked[static_cast<std::size_t>(j) * nu + i]) continue;
                const double d = std::hypot(cu(i) - su, cvv(j) - sv);
                if (d < bestD) { bestD = d; start = j * nu + i; }
            }
        reach.assign(blocked.size(), 0);
        if (start < 0) return false;
        std::vector<int> q{start};
        reach[static_cast<std::size_t>(start)] = 1;
        for (std::size_t h = 0; h < q.size(); ++h) {
            const int c = q[h], i = c % nu, j = c / nu;
            const int nb[4][2] = {{i - 1, j}, {i + 1, j}, {i, j - 1}, {i, j + 1}};
            for (const auto& n : nb) {
                if (n[0] < 0 || n[0] >= nu || n[1] < 0 || n[1] >= nv) continue;
                const std::size_t k = static_cast<std::size_t>(n[1]) * nu + n[0];
                if (blocked[k] || reach[k]) continue;
                reach[k] = 1;
                q.push_back(static_cast<int>(k));
            }
        }
        return true;
    };
    auto reachable = [&](const std::vector<char>& reach, const R2& r, double rad) {
        const double band = rad + 0.15;
        const int i0 = std::max(0, static_cast<int>(std::floor((r.u0 - band - fp.u0) / g))), i1 = std::min(nu - 1, static_cast<int>(std::ceil((r.u1 + band - fp.u0) / g)));
        const int j0 = std::max(0, static_cast<int>(std::floor((r.v0 - band - fp.v0) / g))), j1 = std::min(nv - 1, static_cast<int>(std::ceil((r.v1 + band - fp.v0) / g)));
        for (int j = j0; j <= j1; ++j)
            for (int i = i0; i <= i1; ++i)
                if (reach[static_cast<std::size_t>(j) * nu + i] && dist(r, fp.u0 + (i + 0.5) * g, fp.v0 + (j + 0.5) * g) <= band) return true;
        return false;
    };
    std::vector<char> a, b;
    out.entryOk = pass(0.28, 0.28, a);
    if (!out.entryOk) return out;
    pass(0.28, 0.38, b);
    for (std::size_t k = 0; k < furn.size(); ++k) {
        const std::string name = furnBox[k]->key.empty() ? furnBox[k]->label : furnBox[k]->key;
        if (!reachable(a, furn[k], 0.28)) out.blocked.push_back(name);
        else if (!reachable(b, furn[k], 0.38)) out.narrow.push_back(name);
    }
    // 가구 사이 틈 — 홀 기구끼리, 또는 손으로 놓은(고정·넣은) 가구가 낀 쌍이 마주 보며(겹침 0.2 m 이상) 60 cm 보다 가까우면
    for (std::size_t a2 = 0; a2 < furn.size(); ++a2)
        for (std::size_t b2 = a2 + 1; b2 < furn.size(); ++b2) {
            const PlanBox& A = *furnBox[a2];
            const PlanBox& B = *furnBox[b2];
            const bool handA = A.pinned || A.key.find('+') != std::string::npos, handB = B.pinned || B.key.find('+') != std::string::npos;
            const bool hallPair = !hallName.empty() && A.label == hallName && B.label == hallName;
            if (!hallPair && !handA && !handB) continue;
            const R2& ra = furn[a2];
            const R2& rb = furn[b2];
            const double gu = std::max(ra.u0, rb.u0) - std::min(ra.u1, rb.u1);   // 양수 = 틈, 음수 = 겹친 길이
            const double gv = std::max(ra.v0, rb.v0) - std::min(ra.v1, rb.v1);
            double gap = -1;
            if (gu > 0.005 && gv < -0.2) gap = gu;
            else if (gv > 0.005 && gu < -0.2) gap = gv;
            if (gap > 0 && gap < 0.6 - 1e-6) {
                out.tight.push_back({A.key.empty() ? A.label : A.key, B.key.empty() ? B.label : B.key});
                out.tightGap.push_back(gap);
            }
        }
    out.checked = true;
    return out;
}

// 평면 ↔ JSON(후보지 store.plan · 배치안) — 보고서가 평면도를 그린다. 숫자는 cm 까지
namespace {
mj::Value num2(double x) { return mj::Value::of(std::round(x * 100.0) / 100.0); }
}
mj::Value planToJson(const FloorPlan& fp) {
    mj::Value o = mj::Value::object();
    mj::Value us = mj::Value::array();
    us.a = {num2(fp.u0), num2(fp.v0), num2(fp.u1), num2(fp.v1)};
    o.set("usable", std::move(us));
    mj::Value rings = mj::Value::array();
    for (const auto& r : fp.ringsLocal) {
        mj::Value ring = mj::Value::array();
        for (const auto& pt : r) { ring.a.push_back(num2(pt.first)); ring.a.push_back(num2(pt.second)); }
        rings.a.push_back(std::move(ring));
    }
    o.set("rings", std::move(rings));
    mj::Value boxes = mj::Value::array();
    for (const auto& b : fp.boxes) {
        if (b.cat == "gone") continue;
        mj::Value e = mj::Value::array();
        e.a = {mj::Value::of(b.cat), mj::Value::of(b.label), mj::Value::of(b.key), num2(b.u), num2(b.v), num2(b.w), num2(b.d), num2(b.h),
               num2(b.color.r), num2(b.color.g), num2(b.color.b), mj::Value::of(b.z0)};
        boxes.a.push_back(std::move(e));
    }
    o.set("boxes", std::move(boxes));
    mj::Value texts = mj::Value::array();
    for (const auto& t : fp.texts) {
        mj::Value e = mj::Value::array();
        e.a = {mj::Value::of(t.text), num2(t.u), num2(t.v), num2(t.size)};
        texts.a.push_back(std::move(e));
    }
    o.set("texts", std::move(texts));
    o.set("summary", mj::Value::of(fp.summary));
    o.set("hallPlaced", mj::Value::of(static_cast<double>(fp.hallPlaced)));
    o.set("area", num2(fp.usableArea));
    return o;
}
FloorPlan planFromJson(const mj::Value& v) {
    FloorPlan fp;
    const auto& us = v.arr("usable");
    if (us.size() < 4) { fp.error = "평면이 없습니다"; return fp; }
    fp.u0 = us[0].n; fp.v0 = us[1].n; fp.u1 = us[2].n; fp.v1 = us[3].n;
    for (const auto& r : v.arr("rings")) {
        Ring ring;
        for (std::size_t k = 0; k + 1 < r.a.size(); k += 2) ring.emplace_back(r.a[k].n, r.a[k + 1].n);
        if (ring.size() >= 3) fp.ringsLocal.push_back(std::move(ring));
    }
    for (const auto& e : v.arr("boxes")) {
        if (e.kind != mj::Value::Array || e.a.size() < 11) continue;
        PlanBox b;
        b.cat = e.a[0].s; b.label = e.a[1].s; b.key = e.a[2].s;
        b.u = e.a[3].n; b.v = e.a[4].n; b.w = e.a[5].n; b.d = e.a[6].n; b.h = e.a[7].n;
        b.color = {e.a[8].n, e.a[9].n, e.a[10].n};
        if (e.a.size() > 11) b.z0 = e.a[11].n;
        fp.boxes.push_back(std::move(b));
    }
    for (const auto& e : v.arr("texts"))
        if (e.kind == mj::Value::Array && e.a.size() >= 4) fp.texts.push_back({e.a[0].s, e.a[1].n, e.a[2].n, e.a[3].n});
    fp.summary = v.str("summary");
    fp.hallPlaced = static_cast<int>(v.num("hallPlaced"));
    fp.usableArea = v.num("area");
    fp.ok = true;
    return fp;
}

}  // namespace site
