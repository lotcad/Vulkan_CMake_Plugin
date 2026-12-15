#!/usr/bin/env python3
# 전국주차장정보표준데이터(공공데이터포털 15012896 — 지방자치단체 공영·민영 주차장, 반기마다, 로그인 없이 받음)를 받아
# 상권 플러그인 자료 폴더에 CSV 로 둔다:  <자료 폴더>/parking/전국주차장정보표준데이터_<가장 늦은 기준일 YYYYMMDD>.csv (UTF-8)
#
#   python3 fetch_parking.py [자료 폴더(기본 ~/LotCAD_GIS)]
#
# 포털 화면의 '다운로드' 단추가 쓰는 공개 주소(/download/columList.json · /download/standard.json)를 그대로 쓴다(키 없음).
# 칸: 주차장명 · 주차장구분(공영/민영) · 주차장유형(노상/노외/부설) · 지번주소 · 도로명주소 · 주차구획수 · 요금정보 · 위도 · 경도 · 데이터기준일자
# 플러그인(access.cpp)은 위도·경도·주차구획수로 후보지 둘레 면수를 센다. 거주자우선주차구역은 들어 있지 않다.
import csv, json, os, sys, urllib.parse, urllib.request

PK = '15012896'
REF = f'https://www.data.go.kr/data/{PK}/standard.do'
KEEP = [('PRKPLCE_NM', '주차장명'), ('PRKPLCE_SE', '주차장구분'), ('PRKPLCE_TYPE', '주차장유형'), ('LNMADR', '소재지지번주소'),
        ('RDNMADR', '소재지도로명주소'), ('PRKCMPRT', '주차구획수'), ('PARKINGCHRGE_INFO', '요금정보'), ('LATITUDE', '위도'),
        ('LONGITUDE', '경도'), ('REFERENCE_DATE', '데이터기준일자')]


def get(url):
    req = urllib.request.Request(url, headers={'User-Agent': 'Mozilla/5.0', 'Referer': REF})
    return json.load(urllib.request.urlopen(req, timeout=180))


def main():
    root = os.path.expanduser(sys.argv[1] if len(sys.argv) > 1 else '~/LotCAD_GIS')
    head = get(f'https://www.data.go.kr/download/columList.json?pk={PK}&ext=CSV')
    total, table, cols = head['totalCount'], head['tableVO']['svcTableNm'], head['tableVO']['colNmList']
    print(f'전국 {total:,}곳 받는 중…', flush=True)
    rows, page = [], 1
    while len(rows) < total:
        q = [('publicDataPk', PK), ('svcTableNm', table), ('perPage', '10000'), ('page', str(page)), ('totalCount', str(total))]
        q += [('colNmList', c) for c in cols]
        part = get('https://www.data.go.kr/download/standard.json?' + urllib.parse.urlencode(q))
        if not part:
            break
        rows += part
        print(f'  {len(rows):,} / {total:,}', flush=True)
        page += 1
    ok = [r for r in rows if r.get('LATITUDE') and r.get('LONGITUDE')]
    day = max((r.get('REFERENCE_DATE') or '') for r in rows).replace('-', '') or 'unknown'
    out = os.path.join(root, 'parking', f'전국주차장정보표준데이터_{day}.csv')
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, 'w', encoding='utf-8', newline='') as f:
        w = csv.writer(f)
        w.writerow([k for _, k in KEEP])
        for r in ok:
            w.writerow([(r.get(c) or '').strip() for c, _ in KEEP])
    print(f'{len(ok):,}곳(좌표 있음) / {len(rows):,} → {out}')


if __name__ == '__main__':
    main()
