// 층 윤곽 + 인테리어 컨셉 → 가구 배치(가상) — 엔진과 무관한 부분.
//
// 1) 윤곽(건물통합정보 다각형, m) 안에 들어가는 가장 큰 직사각형을 찾는다(사용 가능 영역).
//    변마다 그 방향으로 돌려 0.25 m 격자에 칠한 뒤 막대그래프 최대 직사각형 → 넓이가 가장 큰 방향.
//    벽 두께·마감으로 0.3 m 들여 놓는다. 긴 변이 u(가로), 짧은 변이 v(깊이).
// 2) 컨셉 글("필라테스 리포머 6대 + 피부관리 방 3개 + 휴식 라운지")을 업종 설정표로 — 낱말 표(kRules)에서
//    홀 가구(리포머·매트·기구·책상·테이블) · 방(관리실·상담실·회의실) · 라운지 · 탈의실 · 카운터를 고른다.
//    숫자는 같은 토막(+ , / · 로 나뉨) 안에서 바로 앞(없으면 뒤) 낱말의 개수.
// 3) 배치: 입구 쪽(u 작은 끝)에 리셉션(+라운지) → 안쪽 벽(v 큰 쪽)을 따라 끝에서부터 방·탈의실 → 그 앞 복도 1.2 m
//    → 남은 곳(복도 앞 · 방 줄이 안 닿은 곳)에 홀 가구를 격자로(가구 사이 띄움은 업종마다).
//    깊이가 모자라면 방 깊이를 줄이고, 그래도 안 되면 방을 빼고 알린다.
//
// 결과는 지역 좌표(u, v — m, 사용 가능 영역 기준)의 상자들과 글. toFile() 로 파일 좌표(m)로 옮긴다.
// 실제 평면도·기둥·코어·창·입구 위치를 모르는 **가상** 배치다(보고서·화면에 그렇게 적는다).
#pragma once

#include "mini_json.h"

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace site {

struct Rgb3 { double r = 0.8, g = 0.8, b = 0.8; };

struct Furn {
    std::string name;
    double w = 1, d = 1, h = 0.75;   // u · v · 높이 (m)
    Rgb3 color;
};

struct RoomSpec {
    std::string label;       // "관리실" · "상담실" · "회의실" · "탈의실"
    std::string style;       // bed · table · locker · empty
    double w = 3.0, d = 3.6; // 방 폭(u) · 깊이(v)
    int count = 1;
};

struct InteriorProgram {
    std::string concept;
    std::vector<std::string> recognized;   // 알아들은 업종 낱말
    bool hasHall = false;
    Furn hallUnit;          // 홀에 깔 가구
    double hallClear = 1.0; // 가구 사이 띄움(m)
    int hallWant = 0;       // 0 = 들어가는 만큼
    std::vector<RoomSpec> rooms;
    bool lounge = false;
    Furn counter;           // 리셉션 카운터(카페는 바, 음식점은 계산대)
    // 주방(음식점) — 입구 반대쪽 끝에 사용 영역 넓이의 이만큼(0 = 없음, 식당 0.3 · 술집 0.2).
    // 안쪽 벽에 냉장고·싱크·조리대·화구, 칸막이 쪽에 작업대, 칸막이에 배식구·직원 문
    double kitchen = 0;
    std::string front = "리셉션";   // 입구 쪽 이름(음식점은 계산대)
    // 배치 방향(후보지 custom "orient" — 사용 영역 직사각형 기준): 입구 쪽 -1 자동(= 0) · 0 u 작은 끝 · 1 u 큰 끝 · 2 v 작은 쪽 · 3 v 큰 쪽,
    // 방 줄은 입구에서 보아 왼쪽 벽이 기본(roomsFlip = 반대쪽), 홀 가구 0 자동 · 1 입구에서 안쪽으로 길게 · 2 입구와 나란히
    int entrySide = -1;
    bool roomsFlip = false;
    int hallDir = 0;
    std::string theme;      // 분위기(바닥·벽 색) — "" 기본 · light · dark · white · concrete (JSON 에는 안 남김 — 후보지 custom 에)
    std::vector<std::string> notes;   // 못 알아들은 것 등
    std::string source = "keywords"; // 누가 읽었나: keywords(낱말 표) · claude
};

// 컨셉 글 → 업종 설정표(낱말 표)
InteriorProgram parseConcept(const std::string& conceptUtf8);
// 설정표 → JSON(딱지·패널에 남김)
mj::Value programToJson(const InteriorProgram& p);
// JSON(programToJson 꼴, 또는 Claude 가 돌려준 꼴 — hasHall 이 있음) → 설정표. 크기·개수는 쓸 만한 범위로 자른다.
// 색은 낱말 표의 같은 이름 가구에서(없으면 기본색)
InteriorProgram programFromJson(const mj::Value& v, const std::string& concept);
// 알아듣는 낱말 목록(안내용)
std::string knownConceptWords();
// 업종 대표 낱말(경쟁 가게 분류·Claude 에게 줄 고르기 목록) — 필라테스 · 요가 · 헬스 · 카페 · … · 마사지
std::vector<std::string> conceptIndustryWords();
// 낱말 표 요약(Claude 에게 기본 가구 크기로 알려 줌) — 줄마다 "필라테스: 홀 리포머 2.4×0.7 m, 띄움 0.9 m, 탈의실"
std::string conceptRulesText();

struct PlanBox {
    std::string cat;     // floor · wall · furn
    std::string label;
    double u = 0, v = 0; // 가운데(지역 m)
    double w = 0, d = 0, h = 0, z0 = 0;
    Rgb3 color;
    std::string key;      // 가구 열쇠 "이름#차례"(리포머#3) — 손으로 고친 자리(고정)를 다시 배치해도 같은 가구에. 입구 표시·바닥·벽은 빈 글
    bool pinned = false;  // 손으로 놓은 자리(applyPins)
};
struct PlanText { std::string text; double u = 0, v = 0, size = 0.35; };

struct FloorPlan {
    bool ok = false;
    std::string error;
    // 지역 → 파일: x = ox + u·ax − v·ay, y = oy + u·ay + v·ax
    double ox = 0, oy = 0, ax = 1, ay = 0;
    double u0 = 0, v0 = 0, u1 = 0, v1 = 0;   // 사용 가능 영역
    std::vector<std::vector<std::pair<double, double>>> ringsLocal;   // 윤곽(지역 m)
    std::vector<PlanBox> boxes;
    std::vector<PlanText> texts;
    std::vector<std::string> notes;
    std::string summary;
    int hallPlaced = 0;
    std::vector<std::pair<std::string, int>> roomsPlaced;   // 방 이름 · 놓은 수(설정표 차례)
    double usableArea = 0;   // 쓴 직사각형(구획) 넓이 m²
    double kitchenArea = 0;  // 주방 넓이 m²(없으면 0)
    bool zoned = false;   // 층이 넓어 일부만 임대 구획으로 잡음

    std::pair<double, double> toFile(double u, double v) const { return {ox + u * ax - v * ay, oy + u * ay + v * ax}; }
};

// 식탁에 딸린 의자 — "N인 식탁"·"N인 테이블" 홀 가구만(다른 가구는 빈 목록). 정사각 4인은 네 면에 하나씩, 나머지는 긴 두 변에 나눠 앉는다.
// 의자 하나 = 앉는 판 + 등받이 상자 둘(cat "chair", 지역 m). fp.boxes 에는 넣지 않는다 — 개수·고정·통로 검사는 식탁 기준 그대로이고,
// 그리는 쪽(장면 메시·보고서 평면도)이 식탁과 한 덩어리로 붙인다. 벽·옆 식탁이 가까우면 식탁 밑으로 밀어 넣고, 그래도 좁으면 그 의자는 뺀다
std::vector<PlanBox> chairsOf(const FloorPlan& fp, const PlanBox& table);
bool hasChairs(const FloorPlan& fp);   // 의자가 딸린 식탁이 있나 — 통로 글에 "의자는 빼고 잼"
// rings = 파일 좌표(m) 고리들(짝홀 채우기). 윤곽이 없거나 너무 작으면 ok = false. prog.theme 이 있으면 바닥·벽 색을 그 분위기로
FloorPlan layoutFloor(const std::vector<std::vector<std::pair<double, double>>>& rings, const InteriorProgram& prog);
// ── 손으로 고친 가구(고정) ────────────────────────────────────────────────
// 사용자가 가구를 옮기거나 돌리면 그 자리를 열쇠(PlanBox::key)로 남겨, 값(개수·띄움·분위기)을 바꿔 다시 배치해도 그 자리에 둔다.
// at = 가운데 u, v · u 방향 길이 w · v 방향 길이 d(돌렸으면 바뀜, 지역 m). removed = 빼기. extra = 복제(열쇠 "이름+n") — 이름·높이·색도 남긴다
struct Pin {
    double u = 0, v = 0, w = 0, d = 0;
    bool removed = false, extra = false;
    std::string label;
    double h = 0.75;
    Rgb3 color;
};
using Pins = std::map<std::string, Pin>;
mj::Value pinsToJson(const Pins& pins);
Pins pinsFromJson(const mj::Value& v);

// 고정 반영(layoutFloor 다음에) — 고정 가구를 그 자리에(바뀐 벽에 걸리면 가까운 빈 곳으로), 거기 겹치는 다른 가구는 같은 구역(방·홀)의
// 가까운 빈 곳으로 비키고 자리가 없으면 뺀다. hallName = 홀 가구 이름(요약·글의 개수를 고쳐 쓴다). 알림은 fp.notes 에
void applyPins(FloorPlan& fp, const Pins& pins, const std::string& hallName);

// 놓은 가구 맞추기 — 10 cm 격자 → 사용 영역 안 → 벽(영역 가장자리·벽 상자)에서 0.3 m 안이면 붙임 → 벽·다른 가구(gap 띄움)와 겹치면
// 4 m 안의 가장 가까운 빈 곳. fp.boxes 는 장애물(같은 key 는 자기라 뺌). 못 찾으면 ok = false(자리는 격자·벽 맞춤까지만)
struct SnapResult { bool ok = false, wall = false, shifted = false; };
SnapResult snapPlace(const FloorPlan& fp, PlanBox& b, double gap);
// 벽에 붙이기 — 사방에서 가장 가까운 벽(영역 가장자리·벽 상자) 쪽으로 밀어 붙인다. 붙일 벽이 없으면 false
bool pushToWall(const FloorPlan& fp, PlanBox& b);

// 평면 ↔ JSON(지역 m, cm 까지) — 후보지 store.plan(고정 반영 전 배치) · 배치안. 보고서가 평면도로 그린다(ox·oy·ax·ay 는 안 남김)
mj::Value planToJson(const FloorPlan& fp);
FloorPlan planFromJson(const mj::Value& v);

// 통로 검사 — 입구에서 사람이 걸어 닿을 수 있나(가구 열쇠, 없으면 이름). blocked = 60 cm 길도 없음 · narrow = 가구 사이 80 cm 미만으로만 닿음.
// entryOk = 입구 둘레에 설 자리가 있음 · checked = 검사함(영역이 너무 넓으면 건너뜀)
// tight = 마주 보는 가구 사이 60 cm 미만(홀 기구끼리 · 손으로 놓은 가구가 낀 쌍) — 열쇠 쌍과 틈(m)
struct AisleResult {
    bool checked = false, entryOk = true;
    std::vector<std::string> blocked, narrow;
    std::vector<std::pair<std::string, std::string>> tight;
    std::vector<double> tightGap;
};
AisleResult checkAisles(const FloorPlan& fp, const std::string& hallName);

// 분위기 — 값 · 이름 (패널 고르기). 바닥판(사용 가능 영역)·방 바닥·벽 색을 바꾼다
std::vector<std::pair<std::string, std::string>> themeOptions();
void applyTheme(FloorPlan& fp, const std::string& theme);

}  // namespace site
