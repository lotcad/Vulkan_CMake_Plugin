# 상권 분석 플러그인 — 주소로 건물 찾기(addr) · 주변 고객(around) · 후보지 목록·비교 보고서 PDF(sites · sitereport).
add_lotcad_plugin(SitePlugin site_plugin.cpp shp_search.cpp shp_search.h
                  site_report.cpp site_report.h pdf_doc.cpp pdf_doc.h mini_json.h bigcorp.h
                  interior_layout.cpp interior_layout.h customers.cpp customers.h regions.cpp regions.h shops.cpp shops.h population.cpp population.h
                  claude_ai.cpp claude_ai.h roads.cpp roads.h data_packs.cpp data_packs.h
                  geo_tiles.cpp geo_tiles.h lot_geo_tile.cpp lot_geo_tile.h ground.cpp ground.h access.cpp access.h)

# 건물통합정보 .dbf 는 CP949 — macOS·Linux 는 iconv 로 바꾼다(Windows 는 코드페이지 949).
# macOS 는 iconv 가 libSystem 밖(libiconv)이라 링크해야 한다. 엔진이 안 들고 있으면 로드가 실패한다.
if(NOT WIN32)
    find_package(Iconv REQUIRED)
    target_link_libraries(SitePlugin PRIVATE Iconv::Iconv)
endif()

# 격자 칸 자료(.lgt · 표 .json.gz)는 gzip — zlib 로 푼다(macOS·Linux 에 기본으로 있음).
find_package(ZLIB REQUIRED)
target_link_libraries(SitePlugin PRIVATE ZLIB::ZLIB)
