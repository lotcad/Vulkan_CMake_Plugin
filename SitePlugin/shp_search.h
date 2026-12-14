// 건물통합정보 SHP 에서 주소(법정동 + 지번)로 건물 찾기 — 엔진과 무관한 부분.
//
// 엔진의 SHP 열기는 반경 안 도형만 올린다(한 번에 5만 동). 서울 70만·경기 230만 동은 통째로 못 여니,
// 먼저 여기서 .dbf 를 훑어 주소에 맞는 레코드를 찾고 → .shx/.shp 로 그 건물 자리를 얻은 뒤 →
// 엔진에 그 자리를 중심으로 열라고 한다(site_plugin.cpp).
//
// 칸(건물통합정보 AL_D010): A2 = PNU, A4 = 법정동 전체 이름("경기도 용인시 수지구 풍덕천동"),
//   A5 = 지번("335-6"), A6 = 1 일반 · 2 산, A9 = 용도, A24 = 건물명, A25 = 동 이름, A26 = 지상 층수.
// .dbf 글은 CP949(EUC-KR) — 묻는 말을 CP949 로 바꿔 바이트로 비교하고, 맞은 것만 UTF-8 로 바꾼다.
#pragma once

#include <atomic>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace site {

// "용인시 풍덕천동 1234-5", "역삼동 산12", "청운동 1번지" → 이름 낱말들 + 지번
// 층도 함께: "역삼동 737 3층", "3/20층"(매물의 해당층/총층), "3층/20층", "지하1층", "B1", "3F", "중/15층"
// 층 뒤의 말은 인테리어 컨셉: "풍덕천동 9-1 2층 필라테스 리포머 6대 + 상담"
struct AddressQuery {
    std::vector<std::string> names;   // UTF-8 — 전부 A4 안에 있어야 한다(지번이 없으면 A4·A24·A25 어디든)
    std::string jibun;                // "1234-5" — 비면 지번 없이 이름만
    bool san = false;                 // 산 지번
    int floor = 0;                    // 0 = 층을 안 적음
    bool basement = false;            // 지하 floor 층
    int totalFloors = 0;              // "3/20층" 의 20 (매물에 적힌 총층 — 건물 자료와 맞춰 본다)
    std::string floorWord;            // "저"·"중"·"고" — 매물이 층을 가렸을 때
    std::string concept;              // 층 뒤의 말
};
AddressQuery parseAddressQuery(const std::string& utf8);

struct BuildingHit {
    std::size_t file = 0;     // ShpSet::files 의 몇 번째
    uint32_t record = 0;      // 0부터
    std::string pnu, dong, jibun, name, block, usage, floors;   // UTF-8
    double minX = 0, minY = 0, maxX = 0, maxY = 0;               // 파일 좌표(투영이면 m)
};

struct ShpFile { std::string shp, dbf, shx; };

// 폴더들 아래(두 단계까지)의 .shp — 옆에 .dbf·.shx 가 있는 것만
std::vector<ShpFile> findShpFiles(const std::vector<std::string>& folders);

// .dbf 첫(지우지 않은) 레코드의 칸 하나(UTF-8) — 파일 이름이 바뀌었을 때 어느 시도인지(A4) 알아보는 데 쓴다
std::string firstRecordField(const ShpFile& file, const char* field);

struct SearchResult {
    std::vector<BuildingHit> hits;
    bool truncated = false;   // maxHits 에서 멈춤
    std::string error;        // 파일을 못 읽음 등(그래도 읽은 데까지의 hits 는 있다)
    double seconds = 0;
};

// .dbf 를 훑는다(작업 스레드에서 불러도 된다). cancel 이 true 가 되면 멈춘다.
SearchResult searchBuildings(const std::vector<ShpFile>& files, const AddressQuery& q,
                             std::size_t maxHits, const std::atomic<bool>* cancel);

// 맞은 레코드들의 바깥 상자를 .shx → .shp 로 채운다
bool fillBounds(const std::vector<ShpFile>& files, std::vector<BuildingHit>& hits, std::string* err);

// 같은 필지(파일 + PNU)끼리 묶음 — 고르는 단위
struct Parcel {
    std::size_t file = 0;
    std::string pnu, dong, jibun;
    std::vector<std::size_t> hits;   // SearchResult::hits 의 몇 번째
};
std::vector<Parcel> groupByParcel(const std::vector<BuildingHit>& hits);

// ── 반경 안 건물(주변 고객) ──────────────────────────────────────────────
// 건물통합정보 A1 = 건물 하나의 식별 번호(엔진이 붙인 확장 데이터 SHP 에도 있다).
// A1 들 → 파일 좌표 상자(합집합). 못 찾으면 false.
bool locateBuildings(const std::vector<ShpFile>& files, const std::vector<std::string>& a1s,
                     double box[4], const std::atomic<bool>* cancel, std::string* err);

// 건물 하나의 윤곽(A1 으로) — 고리마다 점들(파일 좌표 m, 닫는 점 뺌). 구멍 고리도 그대로 담긴다(짝홀 채우기로 쓰면 된다)
struct BuildingShape {
    std::vector<std::vector<std::pair<double, double>>> rings;
    double box[4] = {0, 0, 0, 0};   // 레코드 상자(엔진이 돌출한 건물의 XY 상자와 같다 — 장면 좌표로 옮길 때 기준)
};
bool readBuildingShape(const std::vector<ShpFile>& files, const std::string& a1, BuildingShape& out,
                       const std::atomic<bool>* cancel, std::string* err);

struct Building {
    std::string a1, pnu, dong, jibun, usage, name, block;   // UTF-8
    double area = 0;        // A14 연면적 m²
    double footprint = 0;   // A12 건축면적 m²
    int floors = 0;         // A26 지상 층수
    double cx = 0, cy = 0;  // 상자 가운데(파일 좌표 m)
    double dist = 0;        // 중심에서 m
    double height = 0;      // A16 높이 m(0 = 모름)
    std::vector<std::vector<std::pair<double, double>>> rings;   // withShape 일 때만 — 고리마다 점(파일 좌표 m, 닫는 점 뺌)
};
// 상자 가운데가 (cx,cy) 반경 r 안인 건물 — 모든 파일(서울·경기 모두 EPSG:5186 이라 경계를 넘어도 된다)
// withShape = 윤곽(rings)도 담는다(후보지 지도에서 엔진 열기 없이 실제 모양으로 그릴 때)
std::vector<Building> buildingsWithin(const std::vector<ShpFile>& files, double cx, double cy, double r,
                                      const std::atomic<bool>* cancel, std::string* err, bool withShape = false);

// 주거 건물(용도 공동주택·단독주택) — 주민 표적의 몫을 잴 때
bool isResidentialUsage(const std::string& usageUtf8);
// 주거 건물 연면적 합 — 법정동 코드(PNU 앞 10자리)마다, codes 에 든 동만. .dbf 를 훑으므로 파일·동마다 기억해 두 번째부터 바로
std::map<std::string, double> residentialAreaByDong(const std::vector<ShpFile>& files, const std::set<std::string>& codes,
                                                    const std::atomic<bool>* cancel, std::string* err);

// 상자 가운데가 원 안인 도형 수만(.shp 만 훑는다) — 엔진 열기(5만 동 한도)에 넘길지 미리 볼 때. 취소·못 엶 = -1
long long countWithin(const ShpFile& file, double cx, double cy, double r, const std::atomic<bool>* cancel);

// UTF-8 ↔ CP949 (macOS·Linux = iconv, Windows = 코드페이지 949)
std::string utf8ToCp949(const std::string& s);
std::string cp949ToUtf8(const std::string& s);

}  // namespace site
