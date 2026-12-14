#!/usr/bin/env python3
# 패널 지도(canvas)에 쓸 지역 이름 자리 — 건물통합정보에서 시군구(5자리)·읍면동(8자리)마다 건물 가운데의 평균(EPSG:5186 m)과 건물 수
#   python3 -I make_region_centers.py <자료 폴더(~/LotCAD_GIS)> <내보낼 .h>
# 건물 자료가 없는 PC 에서도 지도에 이름이 나오게 플러그인에 넣는다(수백 KB 아님 — 서울·경기 동 ~1,000곳).
import collections, glob, os, re, struct, sys

def dbf_fields(f):
    h = f.read(32)
    n, hl, rl = struct.unpack('<IHH', h[4:12])
    fs, off = {}, 1
    while True:
        d = f.read(32)
        if d[0] == 0x0D: break
        fs[d[:11].split(b'\0')[0].decode()] = (off, d[16]); off += d[16]
    return n, hl, rl, fs

def main():
    root, out = os.path.expanduser(sys.argv[1]), sys.argv[2]
    acc = {}   # code → [sx, sy, n, name]
    shps = sorted(p for p in glob.glob(os.path.join(root, 'AL_D010_*', '*.shp')) if '.part' not in p)
    for shp in shps:
        base = shp[:-4]
        with open(base + '.dbf', 'rb') as f, open(base + '.shp', 'rb') as g, open(base + '.shx', 'rb') as x:
            n, hl, rl, fs = dbf_fields(f)
            x.seek(100); shx = x.read(8 * n)
            f.seek(hl)
            for i in range(n):
                r = f.read(rl)
                code = r[fs['A3'][0]:fs['A3'][0] + fs['A3'][1]].strip(b' \0').decode()
                if len(code) < 8 or not code.isdigit(): continue
                off, ln = struct.unpack('>ii', shx[i * 8:i * 8 + 8])
                g.seek(off * 2 + 8)
                st, x0, y0, x1, y1 = struct.unpack('<i4d', g.read(36))
                if not st: continue
                cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
                words = r[fs['A4'][0]:fs['A4'][0] + fs['A4'][1]].strip(b' \0').decode('cp949', 'replace').split()
                if len(words) < 2: continue
                gu = len(words) >= 3 and words[1].endswith('시') and words[2].endswith('구')   # 수원시 영통구 — 구가 있는 시
                sgg = words[1] + ' ' + words[2] if gu else words[1]
                emd_at = 3 if gu else 2
                emd = words[emd_at] if len(words) > emd_at else ''
                for key, nm in ((code[:5], sgg), (code[:8], emd)):
                    a = acc.get(key)
                    if a is None:
                        a = acc[key] = [0.0, 0.0, 0, '']
                    a[0] += cx; a[1] += cy; a[2] += 1
                    if not a[3] and nm: a[3] = nm
        print(os.path.basename(shp), len(acc), flush=True)
    rows = sorted((k, v) for k, v in acc.items() if v[2] >= 5 and v[3])
    with open(out, 'w', encoding='utf-8') as o:
        o.write('// 지역 이름 자리(패널 지도) — tools/make_region_centers.py 가 건물통합정보에서 만든 표. 손으로 고치지 않는다.\n')
        o.write('// code 5자리 = 시군구 · 8자리 = 읍면동, x·y = 건물 가운데 평균(EPSG:5186 m), n = 건물 수\n#pragma once\n\n')
        o.write('namespace site {\nstruct RegionCenter { const char* code; const char* name; double x, y; int n; };\n')
        o.write('inline constexpr RegionCenter kRegionCenters[] = {\n')
        for k, v in rows:
            o.write('    {"%s", "%s", %.0f, %.0f, %d},\n' % (k, v[3].replace('"', ''), v[0] / v[2], v[1] / v[2], v[2]))
        o.write('};\n}  // namespace site\n')
    print('지역', len(rows), '→', out)

if __name__ == '__main__':
    main()
