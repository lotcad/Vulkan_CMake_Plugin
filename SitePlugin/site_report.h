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
#include "population.h"

#include <string>
#include <vector>

namespace site {

std::string candidatesPath();
bool loadCandidates(std::vector<mj::Value>& out, std::string* err);
bool saveCandidates(const std::vector<mj::Value>& cands, std::string* err);

struct Settings {
    double wTarget = 35, wComp = 20, wNear = 20, wScale = 15;   // 가중치 0~50 (예시 HTML 의 표적·경쟁·가까움·규모)
    double wAccess = 15;     // 교통(버스·전철 · 주차 · 언덕, access.h) — 12/15 사용자 "상권요소에 중요함"
    // 표적 비율(가정 — 필라테스면 25~49세 여성 비율): 공공(청사) · 대기업 · 그 밖. 예시 HTML 의 38 % · 30 % 를 기본으로(출처 없는 예시값)
    double ratePublic = 0.38, rateCorp = 0.30, targetRate = 0.30;
    double joinRate = 0.02;                          // 가입률(가정)
    double residentRate = 1.0;                       // 주민 표적을 얼마나 셀까(0~1, 1 = 반경 안 고른 성·연령 주민 모두) — 12/14 사용자 "주민도"
    std::string concept = "필라테스인데 방 2개를 만들어 피부관리 기기를 두고, 쉬는 공간도 같이";   // 할 가게 — 모든 후보지에 같이
    std::string industry;    // 경쟁으로 셀 업종(상권업종 소분류, shop_classes.h) — "" = 컨셉 글에서 알아봄(12/14 사용자 "다른 업종")
    bool useClaude = true;
    double ringWidth = 1.0;  // 후보지 지도 반경 원 경계 띠 굵기(배수, 1 = 기본 · 0 = 가는 선만) — 12/15 사용자 "선도 조절할 수 있게"
    // 후보지 지도 땅 높이 보기(칸 방식) — 12/15 사용자 "높이별 색이랑 등고선" · "다른 뷰에서 볼 수 있게"
    int groundView = 0;        // 0 한 가지 색 · 1 높이별 색 · 2 경사(걷기 힘든 곳)
    bool contours = true;      // 등고선
    double groundScale = 1.0;  // 높이 과장(1~5 배) — 바꾸면 지도를 다시 그린다
    bool moveOnPick = true;  // 패널 ⑤ 에서 후보지 이름을 누르면 시점도 그 건물로(끄면 패널만 바뀜)   // 가게 글을 Claude 로 읽기(키가 있을 때) — 끄면 낱말 표만
    Audience audience;   // 고객 성별·연령대(기본 여성 25~49세) — 주민등록 인구가 있으면 표적 비율을 그 시·군·구 자료로
    double rateFor(const std::string& kind) const;
};
// 고객을 셈에 넣나 — 패널에서 체크를 끄면 그 고객에 "off": true(목록에는 남는다)
bool customerOn(const mj::Value& cu);
std::vector<mj::Value> activeCustomers(const mj::Value& cand);   // 셈에 넣는 고객만
double peopleOf(const mj::Value& cand);                          // 그 고객들의 추정 인원 합
// 후보지의 표적 비율 — 주민등록 인구로(그 시·군·구 20~64세 중 고른 성별·연령대 몫), 없으면 -1
double audienceShareOf(const mj::Value& cand, const Settings& s, std::string* region = nullptr);
// 후보지의 표적 = Σ 고객 추정 인원 × 표적 비율(인구 자료 몫, 없으면 구분별 가정값)
double targetOf(const mj::Value& cand, const Settings& s);          // 직장 표적 + 주민 표적 × residentRate
double workerTargetOf(const mj::Value& cand, const Settings& s);    // 고객 사업장 근무자 중 표적
// 주민 표적 = Σ 반경 안 법정동마다 (그 동 고른 성·연령 주민 × 반경 안 주거 연면적 몫). 몫("residents")이 없거나 인구 자료가 없으면 -1
double residentTargetOf(const mj::Value& cand, const Settings& s);
// 주민 표적이 든 동 — "장지동 9,722명의 62% · 송동 …"(큰 차례 n곳)
std::string residentDongsText(const mj::Value& cand, const Settings& s, std::size_t n);
Settings loadSettings();
bool saveSettings(const Settings& s, std::string* err);

struct Ranked {
    std::size_t index = 0;          // cands 의 몇 번째
    double score = 0;               // 0~100
    double target = 0, comp = 0, near = 0, scale = 0;   // 요인 점수 0~1
    double access = -1;             // 교통 0~1 (-1 = 안 잼)
    double targetPeople = 0;        // 표적(명) = 직장 + 주민
    double workerPeople = 0, residentPeople = 0;   // 그중 직장 표적 · 주민 표적(× residentRate)
    double avgDist = 0;             // 고객까지 표적 가중 평균 m
    double walk = 0;                // 그 거리를 걸어서(분, 분당 80 m)
    int compCount = -1;             // 반경 안 경쟁 가게(-1 = 자료 없음)
    double compPer = 0;             // 표적 1천 명당 경쟁 가게
    int hall = -1;                  // 그 층에 들어가는 홀 가구(리포머 …) — -1 = 배치 안 함
    double density = 0;             // 업무시설 연면적 m² / km² (배치가 없을 때 규모 대신)
    std::string reason;
};
// 이번 순위에 쓴 요인(자료가 없는 요인은 빼고 가중치를 다시 나눈다)
struct RankInfo { bool comp = false, capacity = false, access = false; };
RankInfo rankInfo(const std::vector<mj::Value>& cands);
std::vector<Ranked> rankCandidates(const std::vector<mj::Value>& cands, const Settings& s);   // 점수 높은 차례
inline std::vector<Ranked> rankCandidates(const std::vector<mj::Value>& cands) { return rankCandidates(cands, loadSettings()); }

// 보고서 — fontPath 는 glyf TrueType(엔진 fonts/NotoSansKR-Regular.ttf)
bool writeReport(const std::vector<mj::Value>& cands, const std::string& fontPath, const std::string& pdfPath,
                 const std::string& title, std::string* err);

std::string withCommas(double v);
// 후보지의 층 — "3/20층" (층을 안 정했으면 "") · 주소 + 층
std::string floorTextOf(const mj::Value& cand);
std::string addressWithFloor(const mj::Value& cand);
std::string nowText(const char* fmt);
// 후보지 custom(인테리어 고친 것) 한 줄 — "입구 긴 변 ② · 띄움 0.5 m · 손질 2개"(없으면 "가게 글대로")
std::string customText(const mj::Value* custom, int floor);   // strftime 형식, 지금 시각

}  // namespace site
