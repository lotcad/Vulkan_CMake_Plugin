// 반경 안 건물 → 고객 후보(선호 고객 = 청사·대기업·연구소·병원·대형 사업장 + 이름 있는 업무시설) — 엔진과 무관한 부분.
//
// 건물통합정보에는 입주사가 없어 건물 이름(A24)·용도(A9)·연면적(A14)·필지(PNU)로만 가린다.
//   공공       이름에 청사 낱말(시청·구청·경찰서·우체국·행정복지센터 …) — 근린생활시설로 등록된 우체국·119안전센터도. "○○신축공사"는 뺌
//   대기업     이름에 그룹 이름(bigcorp.h) + 업무·연구·공장·창고·방송통신 용도(매장 "삼성프라자"·"LG하이프라자"는 뺌)
//   연구소     교육연구시설 + 이름에 연구·R&D·기술원 …(학교·학원은 뺌)
//   병원       의료시설 + 이름 있음 + 연면적 5천 m² 이상(직원이 고객)
//   대형 사업장  이름이 없어도 한 필지의 공장·창고·연구 연면적 합이 2만 m² 이상(삼성 기흥캠퍼스 = 농서동 산24 의 이름 없는 공장 수십 동)
//   기업·오피스텔  그 밖의 이름 있는 업무시설(주거 브랜드 이름은 오피스텔)
// 추정 인원 = 연면적 ÷ 용도별 1인 면적(가정 — 업무 15 · 연구 20 · 병원 25 · 공장 40 · 창고 100 m²).
#pragma once

#include "shp_search.h"

#include <string>
#include <utility>
#include <vector>

namespace site {

struct Customer {
    std::string kind, group, name, usage, a1, where;   // group = 대기업 그룹
    std::vector<std::string> a1s;                       // 대형 사업장은 여러 동
    double area = 0, dist = 0;
    int floors = 0, buildings = 1;
    long people = 0;
    bool preferred() const { return kind != "기업" && kind != "오피스텔"; }   // 청사·대기업·연구소·병원·대형 사업장
};

struct CustomerScan {
    std::vector<Customer> list;                         // 선호 고객 먼저 maxN 곳, 추정 인원 순
    std::vector<std::pair<std::string, int>> bigCorps;  // 반경 안 대기업 그룹 · 곳 수(이름 기준, 목록 밖도)
    std::vector<std::pair<std::string, int>> kinds;     // 구분 · 곳 수(목록 밖도)
    double officeArea = 0;                              // 업무시설 연면적 합
    std::size_t buildings = 0;                          // 같은 건물 두 번 든 것을 뺀 동 수
    std::vector<std::pair<std::string, std::pair<int, double>>> uses;   // 용도 · (동 수, 연면적), 연면적 순
};

double m2PerPerson(const std::string& usage);
CustomerScan scanCustomers(const std::vector<Building>& all, const std::vector<std::string>& excludeA1s, std::size_t maxN);
// 걸어서(직선 거리 ÷ 분당 80 m) — 실제 길은 더 멀다
inline int walkMinutes(double metres) { return static_cast<int>(metres / 80.0 + 0.5); }

}  // namespace site
