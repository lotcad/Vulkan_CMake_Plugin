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
    Furn counter;           // 리셉션 카운터(카페는 바)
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
    bool zoned = false;   // 층이 넓어 일부만 임대 구획으로 잡음

    std::pair<double, double> toFile(double u, double v) const { return {ox + u * ax - v * ay, oy + u * ay + v * ax}; }
};

// rings = 파일 좌표(m) 고리들(짝홀 채우기). 윤곽이 없거나 너무 작으면 ok = false. prog.theme 이 있으면 바닥·벽 색을 그 분위기로
FloorPlan layoutFloor(const std::vector<std::vector<std::pair<double, double>>>& rings, const InteriorProgram& prog);
// 분위기 — 값 · 이름 (패널 고르기). 바닥판(사용 가능 영역)·방 바닥·벽 색을 바꾼다
std::vector<std::pair<std::string, std::string>> themeOptions();
void applyTheme(FloorPlan& fp, const std::string& theme);

}  // namespace site
