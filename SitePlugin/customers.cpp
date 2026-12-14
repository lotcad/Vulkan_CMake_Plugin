// 반경 안 건물 → 고객 후보. 설명은 customers.h
#include "customers.h"

#include "bigsites.h"

#include "bigcorp.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace site {

namespace {

bool contains(const std::string& s, std::initializer_list<const char*> words) {
    for (const char* w : words) if (s.find(w) != std::string::npos) return true;
    return false;
}

bool residential(const std::string& usage) { return usage == "공동주택" || usage == "단독주택"; }

bool publicName(const std::string& n) {
    if (contains(n, {"신축", "증축", "개축", "조성", "리모델링", "현장"})) return false;   // "○○ 신축공사"
    return contains(n, {"시청", "구청", "군청", "도청", "교육청", "교육지원청", "청사", "지청", "공단", "진흥원", "법원", "검찰", "경찰서",
                        "지구대", "파출소", "소방서", "안전센터", "세무서", "우체국", "행정복지센터", "주민센터", "보건소", "출장소",
                        "정부", "공사", "주민자치센터", "운전면허", "국토관리", "고용센터", "고용노동", "등기소", "병무", "선거관리",
                        "통계청", "국세청", "관세", "출입국", "기상청", "도로공사"});
}

// 건설사 주거 브랜드 — 오피스텔(법상 업무시설)이 대기업으로 잡히지 않게
bool homeyName(const std::string& n) {
    return contains(n, {"오피스텔", "캐슬", "자이", "래미안", "힐스테이트", "푸르지오", "더샵", "아이파크", "e편한세상", "위브", "레지던스",
                        "하우스", "쉐르빌", "하늘채", "에버빌"});
}

bool schoolName(const std::string& n) { return contains(n, {"학교", "유치원", "어린이집", "학원", "대학"}); }

bool researchName(const std::string& n) {
    return !schoolName(n) && contains(n, {"연구", "R&D", "기술원", "테크놀로지", "기술센터", "이노베이션", "캠퍼스"});
}

bool workUsage(const std::string& u) {
    return u == "업무시설" || u == "교육연구시설" || u == "공장" || u == "창고시설" || u == "방송통신시설";
}

long roundPeople(double x) { return std::lround(x / 10.0) * 10; }

std::string lastWord(const std::string& s) {
    const std::size_t p = s.rfind(' ');
    return p == std::string::npos ? s : s.substr(p + 1);
}

// 지번 — PNU 11번째 자리 2 = 산
std::string jibunOf(const Building& b) {
    const bool san = b.pnu.size() > 10 && b.pnu[10] == '2';
    return (san && b.jibun.rfind("\xEC\x82\xB0", 0) != 0 ? "\xEC\x82\xB0" : "") + b.jibun;   // 이미 "산" 이 붙어 오면 그대로
}

}  // namespace

double m2PerPerson(const std::string& usage) {
    if (usage == "업무시설") return 15;
    if (usage == "교육연구시설") return 20;
    if (usage == "의료시설") return 25;
    if (usage == "공장") return 40;
    if (usage == "창고시설") return 100;
    return 20;
}

CustomerScan scanCustomers(const std::vector<Building>& all, const std::vector<std::string>& excludeA1s, std::size_t maxN) {
    CustomerScan out;
    // 같은 건물이 두 번 든 자료(이름·연면적이 같고 A1 만 다르며 한쪽은 용도가 빔 — 역삼동 GS타워) → 하나로, 용도 있는 쪽
    std::vector<Building> bs;
    {
        std::map<std::string, std::size_t> at;
        for (Building b : all) {
            if (b.area <= 0 && b.footprint > 0) b.area = b.footprint * std::max(1, b.floors);   // 연면적이 빈 자료(한국3M 연구소)
            if (b.name.empty() || b.area <= 0) { bs.push_back(b); continue; }
            const std::string key = b.name + "|" + std::to_string(std::llround(b.area));
            auto it = at.find(key);
            if (it == at.end()) { at[key] = bs.size(); bs.push_back(b); }
            else if (bs[it->second].usage.empty() && !b.usage.empty()) bs[it->second] = b;
        }
    }
    out.buildings = bs.size();
    std::map<std::string, std::pair<int, double>> byUse;
    for (const auto& b : bs) {
        auto& u = byUse[b.usage.empty() ? std::string("(용도 없음)") : b.usage];
        u.first += 1;
        u.second += b.area;
        if (b.usage == "업무시설") out.officeArea += b.area;
    }
    out.uses.assign(byUse.begin(), byUse.end());
    std::sort(out.uses.begin(), out.uses.end(), [](const auto& a, const auto& b) { return a.second.second > b.second.second; });

    const std::set<std::string> exclude(excludeA1s.begin(), excludeA1s.end());
    std::vector<Customer> cs;
    std::map<std::string, int> corps;
    std::set<std::string> corpNames;
    std::set<std::string> taken;   // 고객이 된 A1 — 대형 사업장 묶음에서 뺀다
    for (const auto& b : bs) {
        if (b.name.empty() || residential(b.usage) || exclude.count(b.a1)) continue;
        const bool pub = publicName(b.name);
        const bool homey = !pub && homeyName(b.name);
        const std::string group = pub || homey || schoolName(b.name) || !workUsage(b.usage) ? std::string() : bigCorpOf(b.name);
        std::string kind;
        if (pub) kind = "공공";
        else if (!group.empty()) kind = "대기업";
        else if (homey) kind = b.usage == "업무시설" ? "오피스텔" : "";
        else if (b.usage == "교육연구시설" && researchName(b.name)) kind = "연구소";
        else if ((b.usage == "의료시설" || b.name.find("병원") != std::string::npos) && b.area >= 5000) kind = "병원";
        else if (b.usage == "업무시설") kind = "기업";
        if (kind.empty()) continue;
        if (!group.empty() && corpNames.insert(b.name).second) corps[group] += 1;   // 같은 이름 여러 동은 한 곳
        Customer c;
        c.kind = kind;
        c.group = group;
        c.name = b.name;   // 동 이름(A25)은 건물명과 겹치거나 뜻이 없어 안 붙인다
        c.usage = b.usage;
        c.a1 = b.a1;
        c.a1s = {b.a1};
        c.where = b.dong + " " + jibunOf(b);
        c.area = b.area;
        c.dist = b.dist;
        c.floors = b.floors;
        c.people = roundPeople(b.area / m2PerPerson(b.usage));
        cs.push_back(std::move(c));
        taken.insert(b.a1);
    }
    // 대형 사업장 — 고객이 안 된 공장·창고·연구 건물을 필지(PNU)로 묶어 연면적 합 2만 m² 이상
    {
        struct Site { std::vector<const Building*> bs; double area = 0, people = 0; };
        std::map<std::string, Site> sites;
        for (const auto& b : bs) {
            if (taken.count(b.a1) || exclude.count(b.a1) || b.pnu.empty()) continue;
            if (b.usage != "공장" && b.usage != "창고시설" && !(b.usage == "교육연구시설" && !schoolName(b.name))) continue;
            auto& s = sites[b.pnu];
            s.bs.push_back(&b);
            s.area += b.area;
            s.people += b.area / m2PerPerson(b.usage);
        }
        for (auto& [pnu, s] : sites) {
            if (s.area < 20000) continue;
            std::map<std::string, double> useArea;
            const Building* nearest = s.bs.front();
            int floors = 0;
            for (const Building* b : s.bs) {
                useArea[b->usage] += b->area;
                if (b->dist < nearest->dist) nearest = b;
                floors = std::max(floors, b->floors);
            }
            const std::string use = std::max_element(useArea.begin(), useArea.end(), [](auto& a, auto& b) { return a.second < b.second; })->first;
            const std::string useWord = use == "공장" ? "공장" : use == "창고시설" ? "물류·창고" : "연구";
            Customer c;
            c.kind = "대형 사업장";
            // 단지 안 동 이름("나팔꽃동(41)"·"기숙사(A동)")은 단지를 대표하지 못해 주소로 부른다
            c.name = lastWord(nearest->dong) + " " + jibunOf(*nearest) + " " + useWord + " 단지" +
                     (s.bs.size() > 1 ? " " + std::to_string(s.bs.size()) + "동" : std::string());
            // 알려진 대기업 사업장(bigsites.h — 삼성 화성·기흥, SK하이닉스 이천 …)이면 그 회사로. 같은 사업장의 여러 필지는 아래에서 한 곳으로 합친다
            if (const BigSite* big = bigSiteOfPnu(pnu)) {
                c.kind = "대기업";
                c.group = big->group;
                c.name = big->name;
                if (corpNames.insert(c.name).second) corps[c.group] += 1;
            }
            c.usage = use;
            c.where = nearest->dong + " " + jibunOf(*nearest);
            c.a1 = nearest->a1;
            for (const Building* b : s.bs) c.a1s.push_back(b->a1);
            c.area = s.area;
            c.dist = nearest->dist;
            c.floors = floors;
            c.buildings = static_cast<int>(s.bs.size());
            c.people = roundPeople(s.people);
            cs.push_back(std::move(c));
        }
    }
    // 같은 구분·이름은 한 곳으로(본관·부속동 · "삼성전자 정수장" 2동) — 연면적·인원 더하고 가장 가까운 거리
    {
        std::vector<Customer> merged;
        std::map<std::string, std::size_t> at;
        for (auto& c : cs) {
            const std::string key = c.kind + "|" + c.name;
            auto it = at.find(key);
            if (it == at.end()) { at[key] = merged.size(); merged.push_back(std::move(c)); continue; }
            Customer& m = merged[it->second];
            if (c.area > m.area) { m.a1 = c.a1; m.usage = c.usage; m.where = c.where; }
            m.area += c.area;
            m.people += c.people;
            m.dist = std::min(m.dist, c.dist);
            m.floors = std::max(m.floors, c.floors);
            m.buildings += c.buildings;
            m.a1s.insert(m.a1s.end(), c.a1s.begin(), c.a1s.end());
        }
        cs = std::move(merged);
    }
    std::map<std::string, int> kinds;
    for (const auto& c : cs) kinds[c.kind] += 1;
    out.kinds.assign(kinds.begin(), kinds.end());
    std::sort(out.kinds.begin(), out.kinds.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    // 선호 고객 먼저 maxN 곳(그 안에서 추정 인원 순), 남는 자리는 기업·오피스텔
    std::stable_sort(cs.begin(), cs.end(), [](const Customer& a, const Customer& b) {
        if (a.preferred() != b.preferred()) return a.preferred();
        return a.people > b.people;
    });
    if (cs.size() > maxN) cs.resize(maxN);
    std::sort(cs.begin(), cs.end(), [](const Customer& a, const Customer& b) { return a.people > b.people; });
    out.list = std::move(cs);
    out.bigCorps.assign(corps.begin(), corps.end());
    std::sort(out.bigCorps.begin(), out.bigCorps.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    return out;
}

}  // namespace site
