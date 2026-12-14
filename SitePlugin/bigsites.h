// 큰 대기업 사업장(캠퍼스·공장·연구소) — 건물 이름이 비어 있어 bigcorp.h(이름 기준)로는 못 잡는 곳을 필지·자리로.
//
// 건물통합정보에서 삼성 화성·기흥 캠퍼스, SK하이닉스 이천 같은 곳은 수십~수백 동이 이름 없이 "공장"으로만 있다
// (반월동 산16 131동 중 125동 이름 없음 · "S3동" 같은 라인 이름뿐). 그래서 고객 찾기에서 "대형 사업장 … 공장 단지"로만 보였다.
// 여기 적은 필지(PNU)의 대형 사업장은 그 회사 이름 · "대기업"으로 바꾸고(customers.cpp), 후보지 지도에 자리와 거리를 그린다.
//
// 자리 = EPSG:5186(m). 운영 중인 곳은 건물 자료(AL_D010_41_20261209)에서 그 필지 건물들의 가운데·크기를 뽑았다.
// 상가정보(202609) 건물명으로 검산: "삼성전자기흥캠퍼스" = 농서동 산24, "에스케이하이닉스" = 아미리 712-7, "삼성전자평택캠퍼스" = 고덕동 1695.
// 자료에 없는 곳(건설 중)은 둘레 마을 가운데로 잡은 대략 자리 — approx.
// 어느 회사 땅인지는 자료에 없어 알려진 사실로 붙였다 — 틀리면 이 표만 고치면 된다.
#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace site {

struct BigSite {
    const char* name;     // "삼성전자 화성캠퍼스"
    const char* group;    // bigcorp.h 의 그룹 이름(삼성·SK·LG·현대자동차)
    const char* status;   // "운영" · "건설 중" · "조성 중"
    double x, y, r;       // 가운데 · 대략 반지름(m)
    bool approx;          // 자리가 대략(자료에 없음)
    std::vector<std::string> pnus;   // 이 필지의 대형 사업장 = 이 사업장
};

inline const std::vector<BigSite>& bigSites() {
    static const std::vector<BigSite> all = {
        {"삼성전자 화성캠퍼스", "삼성", "운영", 206170, 513300, 900, false, {"4159510500109480000", "4159510500200160000"}},   // 반월동 948 · 산16(S3동)
        {"삼성전자 기흥캠퍼스", "삼성", "운영", 207290, 514431, 650, false, {"4146310900200240000"}},                         // 농서동 산24
        {"삼성전자 수원사업장", "삼성", "운영", 204700, 517300, 800, false, {"4111710100104160000", "4111710100105600000"}},   // 매탄동 416 · 560
        {"삼성전자 평택캠퍼스", "삼성", "운영", 204730, 492967, 1000, false, {}},   // 고덕동 1695 — 건물 자료엔 큰 공장으로 안 잡혀, 상가정보 건물명 "삼성전자평택캠퍼스" 가게 10곳의 자리
        {"삼성전자 용인 국가산단", "삼성", "조성 중", 217568, 506405, 1500, true, {}},                                         // 이동읍·남사읍 마을들 가운데
        {"SK하이닉스 이천캠퍼스", "SK", "운영", 242945, 516943, 550, false, {"4150025330107120007"}},                         // 부발읍 아미리 712-7
        {"SK하이닉스 용인 클러스터", "SK", "건설 중", 227730, 506260, 1200, true, {}},                                        // 원삼면 독성리·고당리·죽능리 가운데
        {"현대자동차 남양연구소", "현대자동차", "운영", 184525, 506189, 1300, false, {"4159125623107720001"}},                // 남양읍 장덕리 772-1
        {"기아 화성공장", "현대자동차", "운영", 180366, 492725, 1000, false, {"4159125029110390000"}},                        // 우정읍 석천리 1039
        {"LG디스플레이 파주", "LG", "운영", 179800, 578900, 500, false, {"4148031023112710000", "4148031023112390000"}},       // 월롱면 덕은리 1271 · 1239
        {"LG전자 평택", "LG", "운영", 207877, 502923, 500, false, {"4122031026100010000"}},                                  // 진위면 청호리 1
    };
    return all;
}

inline const BigSite* bigSiteOfPnu(const std::string& pnu) {
    if (pnu.empty()) return nullptr;
    for (const auto& s : bigSites())
        for (const auto& p : s.pnus)
            if (p == pnu) return &s;
    return nullptr;
}

// (x,y) 에서 가까운 차례 — 가운데까지 거리 m, maxM 안만
inline std::vector<std::pair<const BigSite*, double>> bigSitesNear(double x, double y, double maxM) {
    std::vector<std::pair<const BigSite*, double>> out;
    for (const auto& s : bigSites()) {
        const double d = std::hypot(s.x - x, s.y - y);
        if (d <= maxM) out.push_back({&s, d});
    }
    std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    return out;
}

}  // namespace site
