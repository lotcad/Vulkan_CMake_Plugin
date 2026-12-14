// 경쟁 가게 — 소상공인시장진흥공단 상가(상권)정보(공공데이터포털 15083033, 분기, 이용허락 제한 없음) — 엔진과 무관한 부분.
//
// 파일: 소상공인시장진흥공단_상가(상권)정보_<시도>_<YYYYMM>.csv (UTF-8, 따옴표 CSV, 39칸)
//   칸: 1 상호명 · 8 상권업종소분류명 · 24 지번주소 · 30 건물명 · 35 층정보 · 37 경도 · 38 위도 (0부터)
//   시도 이름: 서울 · 부산 · … · "전남광주"(광주+전남 한 파일)
// 자료 폴더 아래 shops/ 에 두거나, 다운로드 폴더의 소상공인시장진흥공단_상가(상권)정보_YYYYMMDD.zip 을 풀어 둔다.
// 좌표는 경위도(WGS84 ≈ GRS80) → 건물 자료와 같은 EPSG:5186(중부원점 TM)으로 바꿔 반경을 잰다.
#pragma once

#include "interior_layout.h"

#include <atomic>
#include <map>
#include <string>
#include <vector>

namespace site {

struct ShopFile { std::string path, month; std::vector<std::string> sidos; };   // sidos = 시도 코드들
// 폴더들 아래(세 단계까지) 상가정보 csv — 같은 시도가 여럿이면 가장 새 달만
std::vector<ShopFile> findShopFiles(const std::vector<std::string>& folders);
// 시도 코드 → 그 시도와 반경이 넘어갈 만한 이웃 시도 파일들
std::vector<ShopFile> shopFilesFor(const std::vector<ShopFile>& all, const std::string& sidoCode);

// 컨셉의 업종 → 경쟁으로 셀 상권업종소분류명 (필라테스 → 요가/필라테스 학원, 피부관리 → 피부 관리실 …)
struct CompetitorClass { std::string label, cls; };
std::vector<CompetitorClass> competitorClasses(const InteriorProgram& prog);

// ── 업종(상권업종 소분류 247가지 — shop_classes.h) ────────────────────────
// 12/14 사용자 "다른 업종의 가게를 하려고 할 때 어떻게 인지" — 낱말 → 소분류. 치킨집 → 치킨, 국밥 → 국/탕/찌개류, 학원 → 학원 여럿 …
struct IndustryMatch { std::string cls, big; int n = 0; bool sure = false; };   // sure = 이름 그대로·흔한 말 표(하나로 정해도 됨)
std::vector<IndustryMatch> matchIndustry(const std::string& word);   // 맞는 차례(확실한 것 먼저, 그다음 가게 많은 차례)
std::string guessIndustry(const std::string& conceptText);           // 컨셉 글에서 확실히 맞는 첫 소분류, 없으면 ""
bool isShopClass(const std::string& cls);
std::string shopClassBig(const std::string& cls);                    // 대분류("음식"), 모르면 ""

struct Competitor { std::string cls, name, floor, where; double dist = 0; };
struct Competition {
    bool ok = false;
    std::string month, error;
    std::map<std::string, int> counts;       // 소분류 → 반경 안 수
    std::vector<Competitor> nearest;         // 가까운 차례(최대 maxList)
};
Competition countCompetitors(const std::vector<ShopFile>& files, const std::vector<CompetitorClass>& classes,
                             double cx, double cy, double radius, std::size_t maxList, const std::atomic<bool>* cancel);

// 주소로 가게 자리 찾기 — 건물통합정보에 없는 새 건물(준공 뒤 자료가 늦게 들어감)을 상가정보 좌표로 대신한다.
// 지번주소가 names(동 이름 …)를 모두 담고 " [산]지번" 으로 끝나는 가게들을 주소마다 묶는다. 좌표 = 그 가게들 가운데(EPSG:5186)
struct ShopPlace {
    std::string address, building, month;   // 지번주소 · 건물명(가장 많이 적힌 것)
    double x = 0, y = 0;
    int shops = 0, maxFloor = 0;            // 가게 수 · 적힌 가장 높은 지상층
    std::vector<std::string> samples;       // "핸드폰소매업 1층 상호" 몇 개
};
std::vector<ShopPlace> findShopPlaces(const std::vector<ShopFile>& files, const std::vector<std::string>& names, const std::string& jibun,
                                      bool san, const std::atomic<bool>* cancel, bool sameMain = false);

// 경위도 → EPSG:5186 (GRS80, 원점 38°N 127°E, 가산 200,000 · 600,000 m)
void lonLatTo5186(double lon, double lat, double& x, double& y);

// 다운로드 폴더의 상가정보 zip(아직 안 푼 달) — 없으면 빈 글
std::string findNewShopZip(const std::vector<ShopFile>& have, const std::vector<std::string>& extraFolders);
bool extractShopZip(const std::string& zip, const std::string& destRoot, std::string* outDir, std::string* err);

}  // namespace site
