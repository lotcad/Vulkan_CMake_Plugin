// 후보지 목록(탭과 상관없이 한곳) · 점수 · 비교 보고서 PDF — 엔진과 무관한 부분.
//
// 목록: ~/.lotcad/site_candidates.json — {"version":1,"candidates":[후보지…]}
//   후보지 = around 가 만든 글(딱지와 같은 모양): letter, address, a1, radius, m2PerPerson, customers[{kind,name,a1,area,floors,dist,people}],
//            people, officeArea, buildings, uses[{name,count,area}], centre[x,y], epsg, savedAt,
//            floor·floors(그 건물 몇 층 — 주소에 적은 층 또는 층 배치), concept·interior(층 배치 컨셉·요약)
// 점수(키 없이 되는 것만): 표적 고객 · 가까움 · 규모 가중치(기본 35 · 20 · 15) → 100점으로 환산.
//   경쟁 적음 · 지금 영업 은 상가(상권)정보가 있어야 해서 빼고, 보고서에 그렇게 적는다.
// 설정 ~/.lotcad/site_settings.json: 가중치 + 표적 비율(근무 인원 중 업종 표적, 기본 30 % 가정) · 가입률(표적 중 회원, 기본 2 % 가정)
#pragma once

#include "mini_json.h"

#include <string>
#include <vector>

namespace site {

std::string candidatesPath();
bool loadCandidates(std::vector<mj::Value>& out, std::string* err);
bool saveCandidates(const std::vector<mj::Value>& cands, std::string* err);

struct Settings {
    double wTarget = 35, wNear = 20, wScale = 15;   // 가중치 0~50
    double targetRate = 0.30;                        // 표적 비율(가정 — 예: 필라테스면 25~49세 여성 비율)
    double joinRate = 0.02;                          // 가입률(가정)
};
Settings loadSettings();
bool saveSettings(const Settings& s, std::string* err);

struct Ranked {
    std::size_t index = 0;          // cands 의 몇 번째
    double score = 0;               // 0~100
    double target = 0, near = 0, scale = 0;   // 0~1
    double avgDist = 0;             // 고객까지 인원 가중 평균 m
    double density = 0;             // 업무시설 연면적 m² / km²
    std::string reason;
};
std::vector<Ranked> rankCandidates(const std::vector<mj::Value>& cands, const Settings& s);   // 점수 높은 차례
inline std::vector<Ranked> rankCandidates(const std::vector<mj::Value>& cands) { return rankCandidates(cands, loadSettings()); }

// 보고서 — fontPath 는 glyf TrueType(엔진 fonts/NotoSansKR-Regular.ttf)
bool writeReport(const std::vector<mj::Value>& cands, const std::string& fontPath, const std::string& pdfPath,
                 const std::string& title, std::string* err);

std::string withCommas(double v);
// 후보지의 층 — "3/20층" (층을 안 정했으면 "") · 주소 + 층
std::string floorTextOf(const mj::Value& cand);
std::string addressWithFloor(const mj::Value& cand);
std::string nowText(const char* fmt);   // strftime 형식, 지금 시각

}  // namespace site
