// 시도별 자료 — 어느 지역이든 자동으로(엔진과 무관한 부분).
//
// 건물통합정보는 시도마다 한 묶음(AL_D010_<시도 코드>_<날짜>.zip, 경기처럼 크면 .shp 가 여럿)이다.
//  · 자료 폴더의 .shp 를 시도별로 묶고, 같은 시도에 날짜가 여럿이면 가장 새것만 쓴다(옛것과 겹쳐 두 번 세지 않게).
//    파일 이름이 바뀌었으면 .dbf 첫 레코드의 법정동 코드(A3) 앞 두 자리로 시도를 알아본다.
//  · 주소에 시도·시군(·이름이 하나뿐인 구)이 있으면 그 시도 파일만 훑는다 — 전국을 다 받아도 빠르게.
//    없는 시도를 물으면 어느 파일(AL_D010_26 …)이 필요한지 알린다.
//  · 다운로드 폴더(맥은 iCloud 다운로드도)에 아직 안 푼 AL_D010_*.zip 이 있으면 자료 폴더에 푼다.
//  · .prj 로 좌표계를 읽어, 반경 찾기에서 좌표계가 다른 파일은 섞지 않는다(지금 받은 자료는 모두 EPSG:5186).
#pragma once

#include "shp_search.h"

#include <string>
#include <vector>

namespace site {

struct Sido { const char* code; const char* full; const char* shortName; };
const std::vector<Sido>& sidos();
std::string normalizeSidoCode(const std::string& code);   // 옛 코드 42(강원)·45(전북) → 51·52
std::string sidoShort(const std::string& code);           // "26" → "부산", 모르면 코드 그대로
std::string sidoFull(const std::string& code);

// 주소 낱말 하나가 시도 이름(서울·부산광역시·강원도 …)이면 그 코드, 아니면 ""
std::string sidoOfWord(const std::string& word);
// 주소 낱말들 → 시도 코드들(시도·시군·이름이 하나뿐인 구로). 모르면 빈 목록, 겹치면(고성군) 여럿
std::vector<std::string> regionsOfWords(const std::vector<std::string>& words);

// "AL_D010_41_20261209(2)" → 41, 20261209
bool parseDataName(const std::string& stem, std::string& code, std::string& date);

struct DataSet {
    std::string code, date;      // code "" = 모름(어느 시도든 훑는다)
    std::vector<ShpFile> files;
    std::string proj;            // 좌표계 열쇠(.prj) — "" = 모름
};
struct DataIndex {
    std::vector<DataSet> sets;               // 시도마다 가장 새것 하나
    std::vector<std::string> superseded;     // 더 새 날짜가 있어 안 쓰는 .shp
    std::vector<ShpFile> all() const;
    // 그 시도들(+ 시도를 모르는 파일). codes 가 비면 전부
    std::vector<ShpFile> forRegions(const std::vector<std::string>& codes) const;
    bool has(const std::string& code) const;
    std::string summary() const;             // "서울 · 경기" (없으면 "없음")
};
DataIndex indexData(const std::vector<ShpFile>& files);

// .prj 의 투영 이름 + 매개변수(중앙 경선·원점 …) — 같으면 같은 좌표계
std::string projectionKey(const std::string& shpPath);
// 좌표계별 묶음(모르는 "" 는 첫 묶음에 붙인다) — 반경 찾기는 한 묶음 안에서만
std::vector<std::vector<ShpFile>> filesByProjection(const DataIndex& idx);

// ── 내려받은 zip ──────────────────────────────────────────────────────────
struct ZipFound { std::string path, code, date; };
std::vector<std::string> downloadFolders();                 // ~/Downloads · iCloud 다운로드 · 바탕화면
// 아직 안 푼 것 — 같은 시도에 같거나 더 새 날짜가 이미 있으면 뺀다. 같은 이름 사본(" 2.zip")은 하나만
std::vector<ZipFound> findNewZips(const DataIndex& have, const std::vector<std::string>& extraFolders);
// destRoot/AL_D010_<code>_<date>/ 에 푼다(…part 에 풀고 다 되면 이름을 바꾼다 — 반쯤 푼 것을 쓰지 않게)
bool extractZip(const ZipFound& z, const std::string& destRoot, std::string* outDir, std::string* err);
// zip 을 dir 에 그대로 푼다(dir 은 만든다)
bool unzipInto(const std::string& zip, const std::string& dir, std::string* err);

}  // namespace site
