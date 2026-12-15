#!/usr/bin/env python3
# 상권 플러그인 배포용 자료 묶음 만들기 — GitHub Releases 에 올릴 시·군 zip + manifest.json
#
#   python3 -I make_data_packs.py <자료 폴더(~/LotCAD_GIS)> <내보낼 폴더> [시도 코드 …]   (시도를 안 주면 자료 폴더에 있는 건물 자료 전부)
#
# 묶음(zip 안 경로 = 자료 폴더 안 경로 그대로 — 플러그인이 받아서 자료 폴더에 풀면 지금 찾기 규칙대로 읽힌다):
#   bld-<시군 코드>.zip  AL_D010_<시도>_<날짜>/AL_D010_<시도>_<날짜>(<시군 코드>).shp·shx·dbf·prj·cpg
#                        건물통합정보에서 플러그인·엔진이 쓰는 14칸만(A0~A6·A9·A12·A14·A16·A24~A26), 시군(앞 4자리)마다 한 파일.
#                        같은 건물 번호(A1)가 여러 파일에 들면 한 번만.
#   shops-<시도>.zip     shops/<YYYYMM>/소상공인시장진흥공단_상가(상권)정보_<시도>_<YYYYMM>.csv — 칸 순서 그대로, 안 쓰는 칸은 비움
#   roads.zip            osm/gis_osm_roads_free_1.* — 고른 시도 범위(경위도 상자)만 · fclass·name 두 칸 (OpenStreetMap, ODbL)
#   access.zip           교통 점수(access.cpp) — osm/gis_osm_transport_free_1.*(버스 정류장·역) · osm/gis_osm_traffic_free_1.* ·
#                        osm/gis_osm_traffic_a_free_1.*(주차장 점·면) 고른 시도 범위만 · fclass·name 두 칸 (OpenStreetMap, ODbL)
#                        + parking/전국주차장정보표준데이터_<기준일>.csv(fetch_parking.py 가 받은 것, 고른 시도 범위만)
#   population.zip       population/지역별(법정동) 성별 연령별 주민등록 인구수_<날짜>.csv 그대로
#   manifest.json        {"format":1, "made", "packs":[{id, kind, sido, name, file, bytes, sha256, files:[자료 폴더 안 경로]}]}
#
# 출처 표기: 국토교통부 GIS건물통합정보(국가공간정보포털) · 소상공인시장진흥공단 상가(상권)정보 · 행정안전부 주민등록 인구 ·
#            © OpenStreetMap contributors (ODbL)
import collections, csv, datetime, glob, hashlib, json, os, re, struct, sys, time, zipfile

KEEP = ['A0', 'A1', 'A2', 'A3', 'A4', 'A5', 'A6', 'A9', 'A12', 'A14', 'A16', 'A24', 'A25', 'A26']
NUMFMT = {'A0': (9, 0), 'A12': (12, 2), 'A14': (12, 2), 'A16': (8, 2), 'A26': (4, 0)}
SHOP_COLS = {1, 2, 8, 24, 30, 35, 37, 38}   # 상호명·지점명·소분류명·지번주소·건물명·층정보·경도·위도 (shops.cpp)
SIDO = {   # 코드: (상가정보 파일 이름, 경위도 상자 — 도로 자르기, 대략 + 여유)
    '11': ('서울', (126.76, 37.41, 127.19, 37.72)), '26': ('부산', (128.75, 34.87, 129.31, 35.40)),
    '27': ('대구', (128.35, 35.60, 128.77, 36.32)), '28': ('인천', (124.60, 37.00, 126.80, 37.99)),
    '29': ('전남광주', (126.64, 35.05, 127.02, 35.26)), '30': ('대전', (127.24, 36.18, 127.56, 36.50)),
    '31': ('울산', (128.95, 35.32, 129.47, 35.73)), '36': ('세종', (127.06, 36.40, 127.40, 36.73)),
    '41': ('경기', (126.37, 36.89, 127.86, 38.29)), '43': ('충북', (127.27, 36.00, 128.66, 37.26)),
    '44': ('충남', (125.97, 35.97, 127.64, 37.07)), '46': ('전남광주', (125.06, 33.86, 127.90, 35.51)),
    '47': ('경북', (128.07, 35.57, 130.95, 37.56)), '48': ('경남', (127.57, 34.47, 129.27, 35.91)),
    '50': ('제주', (126.14, 33.11, 126.98, 33.57)), '51': ('강원', (127.08, 37.03, 129.37, 38.62)),
    '52': ('전북', (125.98, 35.28, 127.92, 36.16)),
}
CHUNK = 20000


def log(*a):
    print(*a, flush=True)


def dbf_fields(f):
    h = f.read(32)
    n, hl, rl = struct.unpack('<IHH', h[4:12])
    fs, off = [], 1
    while True:
        d = f.read(32)
        if d[0] == 0x0D:
            break
        fs.append((d[:11].split(b'\0')[0].decode(), chr(d[11]), d[16], off))
        off += d[16]
    return n, hl, rl, {nm: (o, l) for nm, t, l, o in fs}


def clean(b):
    return b.replace(b'\0', b' ').strip()


def write_dbf_header(fh, n, fields):   # fields = [(이름, 'C'|'N', 폭, 소수)]
    hl = 32 + 32 * len(fields) + 1
    rl = 1 + sum(w for _, _, w, _ in fields)
    fh.write(struct.pack('<BBBBIHH20x', 3, 126, 12, 14, n, hl, rl))
    for nm, t, w, d in fields:
        fh.write(nm.encode().ljust(11, b'\0') + t.encode() + b'\0' * 4 + bytes([w, d]) + b'\0' * 14)
    fh.write(b'\x0d')


class ShpOut:
    """shp·shx·dbf 를 한 레코드씩 — 끝에 머리(개수·상자)를 채운다"""
    def __init__(self, base, fields, shape_type):
        self.base, self.fields, self.n, self.st = base, fields, 0, shape_type
        os.makedirs(os.path.dirname(base), exist_ok=True)
        self.shp = open(base + '.shp', 'wb'); self.shx = open(base + '.shx', 'wb'); self.dbf = open(base + '.dbf', 'wb')
        self.shp.write(b'\0' * 100); self.shx.write(b'\0' * 100)
        self.dbf.write(b'\0' * (32 + 32 * len(fields) + 1))
        self.bb = [1e300, 1e300, -1e300, -1e300]

    def add(self, rec, geom):
        self.dbf.write(rec)
        self.shx.write(struct.pack('>ii', self.shp.tell() // 2, len(geom) // 2))
        self.shp.write(struct.pack('>ii', self.n + 1, len(geom) // 2)); self.shp.write(geom)
        self.n += 1
        if len(geom) == 20:   # 점 — 상자 없이 x·y
            st, x, y = struct.unpack('<i2d', geom)
            if st:
                self.st = st
                self.bb = [min(self.bb[0], x), min(self.bb[1], y), max(self.bb[2], x), max(self.bb[3], y)]
        elif len(geom) >= 36:
            st, x0, y0, x1, y1 = struct.unpack('<i4d', geom[:36])
            if st:
                self.st = st
                self.bb = [min(self.bb[0], x0), min(self.bb[1], y0), max(self.bb[2], x1), max(self.bb[3], y1)]

    def close(self, prj, cpg):
        self.dbf.write(b'\x1a'); self.dbf.seek(0); write_dbf_header(self.dbf, self.n, self.fields); self.dbf.close()
        for fh in (self.shp, self.shx):
            size = fh.seek(0, 2) // 2
            fh.seek(0)
            fh.write(struct.pack('>i20xi', 9994, size) + struct.pack('<ii4d32x', 1000, self.st, *self.bb))
            fh.close()
        with open(self.base + '.prj', 'w') as f: f.write(prj)
        if cpg:
            with open(self.base + '.cpg', 'w') as f: f.write(cpg)


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


def zip_pack(out_dir, pack_id, root, rel_files):
    z = os.path.join(out_dir, pack_id + '.zip')
    with zipfile.ZipFile(z, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        for rel in rel_files:
            zf.write(os.path.join(root, rel), rel)
    return z


def building_packs(src_root, sido, stage, out_dir):
    dirs = sorted(d for d in glob.glob(os.path.join(src_root, f'AL_D010_{sido}_*')) if os.path.isdir(d) and not d.endswith('.part'))
    if not dirs:
        log(f'  건물 {sido}: 자료 없음'); return []
    src = dirs[-1]
    stem = os.path.basename(src)   # AL_D010_41_20261209
    shps = sorted(glob.glob(os.path.join(src, '*.shp')))
    t0 = time.time()
    maxlen = collections.Counter(); names = {}
    for shp in shps:   # 1) 글 칸 폭 · 시군 이름
        with open(shp[:-4] + '.dbf', 'rb') as f:
            n, hl, rl, idx = dbf_fields(f)
            f.seek(hl); left = n
            while left:
                k = min(left, CHUNK); left -= k
                buf = f.read(k * rl)
                for i in range(k):
                    r = buf[i * rl:(i + 1) * rl]
                    for nm in KEEP:
                        if nm in NUMFMT: continue
                        o, l = idx[nm]
                        v = len(clean(r[o:o + l]))
                        if v > maxlen[nm]: maxlen[nm] = v
                    key = clean(r[idx['A3'][0]:idx['A3'][0] + 4]).decode() + '0'
                    if key not in names:
                        w = clean(r[idx['A4'][0]:idx['A4'][0] + idx['A4'][1]]).decode('cp949', 'replace').split()
                        if len(w) >= 2: names[key] = w[1]
    fields = [(nm, 'N', NUMFMT[nm][0], NUMFMT[nm][1]) if nm in NUMFMT else (nm, 'C', max(1, maxlen[nm]), 0) for nm in KEEP]
    outs, seen, prj = {}, set(), ''
    for shp in shps:   # 2) 시군마다 쓰기
        base = shp[:-4]
        prj = open(base + '.prj').read()
        with open(base + '.dbf', 'rb') as f, open(base + '.shp', 'rb') as g, open(base + '.shx', 'rb') as x:
            n, hl, rl, idx = dbf_fields(f)
            x.seek(100); shx = x.read(8 * n)
            f.seek(hl); i = 0
            while i < n:
                k = min(n - i, CHUNK)
                buf = f.read(k * rl)
                for j in range(k):
                    r = buf[j * rl:(j + 1) * rl]
                    a1 = r[idx['A1'][0]:idx['A1'][0] + idx['A1'][1]]
                    if a1 in seen: continue
                    seen.add(a1)
                    off, ln = struct.unpack('>ii', shx[(i + j) * 8:(i + j) * 8 + 8])
                    g.seek(off * 2 + 8); geom = g.read(ln * 2)
                    rec = [b' ']
                    for nm, t, w, d in fields:
                        o, l = idx[nm]
                        v = clean(r[o:o + l])
                        if t == 'N':
                            try: v = (('%.' + str(d) + 'f') % float(v or 0)).encode()
                            except ValueError: v = b'0'
                            rec.append(v[:w].rjust(w))
                        else:
                            rec.append(v.ljust(w))
                    key = clean(r[idx['A3'][0]:idx['A3'][0] + 4]).decode() + '0'
                    if key not in outs:
                        outs[key] = ShpOut(os.path.join(stage, stem, f'{stem}({key})'), fields, 5)
                    outs[key].add(b''.join(rec), geom)
                i += k
    packs = []
    for key, o in sorted(outs.items()):
        o.close(prj, 'EUC-KR')
        rel = [os.path.join(stem, f'{stem}({key})' + e) for e in ('.shp', '.shx', '.dbf', '.prj', '.cpg')]
        pid = f'bld-{key}'
        z = zip_pack(out_dir, pid, stage, rel)
        packs.append({'id': pid, 'kind': 'building', 'sido': sido, 'region': key,
                      'name': f'{SIDO.get(sido, (sido,))[0]} {names.get(key, key)} 건물', 'count': o.n,
                      'file': os.path.basename(z), 'bytes': os.path.getsize(z), 'sha256': sha256(z), 'files': rel})
    log(f'  건물 {sido}: {sum(p["count"] for p in packs):,}동 → {len(packs)}묶음 · zip {sum(p["bytes"] for p in packs)/1e6:.0f} MB · {time.time()-t0:.0f}초')
    return packs


def shops_pack(src_root, sido, stage, out_dir):
    name = SIDO[sido][0]
    files = sorted(glob.glob(os.path.join(src_root, 'shops', '*', f'소상공인시장진흥공단_상가(상권)정보_{name}_*.csv')))
    if not files:
        log(f'  가게 {sido}: 자료 없음'); return []
    src = files[-1]
    month = os.path.basename(os.path.dirname(src))
    rel = os.path.join('shops', month, os.path.basename(src))
    dst = os.path.join(stage, rel); os.makedirs(os.path.dirname(dst), exist_ok=True)
    n = 0
    with open(src, encoding='utf-8', newline='') as f, open(dst, 'w', encoding='utf-8', newline='') as g:
        w = csv.writer(g, quoting=csv.QUOTE_MINIMAL)
        for k, row in enumerate(csv.reader(f)):
            w.writerow(row if k == 0 else [v if i in SHOP_COLS else '' for i, v in enumerate(row)]); n += 1
    pid = f'shops-{sido}'
    z = zip_pack(out_dir, pid, stage, [rel])
    log(f'  가게 {sido}: {n-1:,}곳 · zip {os.path.getsize(z)/1e6:.0f} MB')
    return [{'id': pid, 'kind': 'shops', 'sido': sido, 'name': f'{name} 상가정보 {month}', 'count': n - 1,
             'file': os.path.basename(z), 'bytes': os.path.getsize(z), 'sha256': sha256(z), 'files': [rel]}]


def roads_pack(src_root, sidos, stage, out_dir):
    base = os.path.join(src_root, 'osm', 'gis_osm_roads_free_1')
    if not os.path.exists(base + '.shp'):
        log('  도로: 자료 없음'); return []
    boxes = [SIDO[s][1] for s in sidos if s in SIDO]
    with open(base + '.dbf', 'rb') as f:
        n, hl, rl, idx = dbf_fields(f)
        f.seek(hl); dbf = f.read(n * rl)
    with open(base + '.shx', 'rb') as x:
        x.seek(100); shx = x.read(8 * n)
    keep, wname = [], 1
    with open(base + '.shp', 'rb') as g:
        for i in range(n):
            off, ln = struct.unpack('>ii', shx[i * 8:i * 8 + 8])
            g.seek(off * 2 + 8)
            st, x0, y0, x1, y1 = struct.unpack('<i4d', g.read(36))
            if not any(x1 >= b[0] - 0.05 and x0 <= b[2] + 0.05 and y1 >= b[1] - 0.05 and y0 <= b[3] + 0.05 for b in boxes):
                continue
            r = dbf[i * rl:(i + 1) * rl]
            fc = clean(r[idx['fclass'][0]:idx['fclass'][0] + idx['fclass'][1]])
            nm = clean(r[idx['name'][0]:idx['name'][0] + idx['name'][1]])
            wname = max(wname, len(nm))
            keep.append((off, ln, fc, nm))
        rel_base = os.path.join('osm', 'gis_osm_roads_free_1')
        o = ShpOut(os.path.join(stage, rel_base), [('fclass', 'C', 28, 0), ('name', 'C', wname, 0)], 3)
        for off, ln, fc, nm in keep:
            g.seek(off * 2 + 8)
            o.add(b' ' + fc.ljust(28)[:28] + nm.ljust(wname), g.read(ln * 2))
    o.close(open(base + '.prj').read(), open(base + '.cpg').read() if os.path.exists(base + '.cpg') else 'UTF-8')
    rel = [rel_base + e for e in ('.shp', '.shx', '.dbf', '.prj', '.cpg')]
    readme = os.path.join(src_root, 'osm', 'README')
    if os.path.exists(readme):
        os.makedirs(os.path.join(stage, 'osm'), exist_ok=True)
        with open(readme, 'rb') as a, open(os.path.join(stage, 'osm', 'README'), 'wb') as b: b.write(a.read())
        rel.append(os.path.join('osm', 'README'))
    z = zip_pack(out_dir, 'roads', stage, rel)
    log(f'  도로: 전국 {n:,} → {len(keep):,}개 · zip {os.path.getsize(z)/1e6:.0f} MB')
    return [{'id': 'roads', 'kind': 'roads', 'sido': ','.join(sidos), 'name': '도로(OpenStreetMap)', 'count': len(keep),
             'file': os.path.basename(z), 'bytes': os.path.getsize(z), 'sha256': sha256(z), 'files': rel}]


ACCESS_LAYERS = [   # (층, 남길 fclass)
    ('gis_osm_transport_free_1', {'bus_stop', 'bus_station', 'railway_station', 'railway_halt', 'tram_stop'}),
    ('gis_osm_traffic_free_1', {'parking', 'parking_multistorey', 'parking_underground'}),
    ('gis_osm_traffic_a_free_1', {'parking', 'parking_multistorey', 'parking_underground'}),
]


def access_pack(src_root, sidos, stage, out_dir):
    boxes = [SIDO[s][1] for s in sidos if s in SIDO]
    inside = lambda x0, y0, x1, y1: any(x1 >= b[0] - 0.05 and x0 <= b[2] + 0.05 and y1 >= b[1] - 0.05 and y0 <= b[3] + 0.05 for b in boxes)
    rel, counts = [], {}
    for layer, keep_cls in ACCESS_LAYERS:
        base = os.path.join(src_root, 'osm', layer)
        if not os.path.exists(base + '.shp'):
            log(f'  교통: {layer} 없음 — 오픈스트리트맵 zip 에서 풀어 두세요'); continue
        with open(base + '.dbf', 'rb') as f:
            n, hl, rl, idx = dbf_fields(f)
            f.seek(hl); dbf = f.read(n * rl)
        with open(base + '.shx', 'rb') as x:
            x.seek(100); shx = x.read(8 * n)
        keep, wname = [], 1
        with open(base + '.shp', 'rb') as g:
            for i in range(n):
                r = dbf[i * rl:(i + 1) * rl]
                fc = clean(r[idx['fclass'][0]:idx['fclass'][0] + idx['fclass'][1]])
                if fc.decode() not in keep_cls:
                    continue
                off, ln = struct.unpack('>ii', shx[i * 8:i * 8 + 8])
                g.seek(off * 2 + 8)
                head = g.read(36)
                st = struct.unpack('<i', head[:4])[0]
                if st == 1:
                    x0, y0 = struct.unpack('<2d', head[4:20]); x1, y1 = x0, y0
                elif st == 5:
                    x0, y0, x1, y1 = struct.unpack('<4d', head[4:36])
                else:
                    continue
                if not inside(x0, y0, x1, y1):
                    continue
                nm = clean(r[idx['name'][0]:idx['name'][0] + idx['name'][1]])
                wname = max(wname, len(nm))
                keep.append((off, ln, fc, nm))
            rb = os.path.join('osm', layer)
            o = ShpOut(os.path.join(stage, rb), [('fclass', 'C', 28, 0), ('name', 'C', wname, 0)], 5 if layer.endswith('_a_free_1') else 1)
            for off, ln, fc, nm in keep:
                g.seek(off * 2 + 8)
                o.add(b' ' + fc.ljust(28)[:28] + nm.ljust(wname), g.read(ln * 2))
        o.close(open(base + '.prj').read(), open(base + '.cpg').read() if os.path.exists(base + '.cpg') else 'UTF-8')
        rel += [rb + e for e in ('.shp', '.shx', '.dbf', '.prj', '.cpg')]
        counts[layer] = len(keep)
    pk = sorted(glob.glob(os.path.join(src_root, 'parking', '전국주차장정보표준데이터_*.csv')))
    if pk:
        r2 = os.path.join('parking', os.path.basename(pk[-1]))
        dst = os.path.join(stage, r2); os.makedirs(os.path.dirname(dst), exist_ok=True)
        m = 0
        with open(pk[-1], encoding='utf-8', newline='') as f, open(dst, 'w', encoding='utf-8', newline='') as g:
            rd, w = csv.reader(f), csv.writer(g)
            head = next(rd); w.writerow(head)
            la, lo = head.index('위도'), head.index('경도')
            for row in rd:
                try: y, x = float(row[la]), float(row[lo])
                except (ValueError, IndexError): continue
                if inside(x, y, x, y): w.writerow(row); m += 1
        rel.append(r2); counts['parking'] = m
    else:
        log('  교통: 주차장 표준데이터 없음 — tools/fetch_parking.py 로 받으세요')
    if not rel:
        return []
    z = zip_pack(out_dir, 'access', stage, rel)
    log(f'  교통: {counts} · zip {os.path.getsize(z)/1e6:.1f} MB')
    return [{'id': 'access', 'kind': 'access', 'sido': ','.join(sidos), 'name': '교통(정류장·역·주차장)', 'count': sum(counts.values()),
             'file': os.path.basename(z), 'bytes': os.path.getsize(z), 'sha256': sha256(z), 'files': rel}]


def population_pack(src_root, stage, out_dir):
    files = sorted(glob.glob(os.path.join(src_root, 'population', '*성별 연령별 주민등록 인구수*.csv')))
    if not files:
        log('  인구: 자료 없음'); return []
    rel = os.path.join('population', os.path.basename(files[-1]))
    z = zip_pack(out_dir, 'population', src_root, [rel])
    log(f'  인구: zip {os.path.getsize(z)/1e6:.1f} MB')
    return [{'id': 'population', 'kind': 'population', 'sido': '', 'name': '주민등록 인구(법정동 성별·연령)',
             'file': os.path.basename(z), 'bytes': os.path.getsize(z), 'sha256': sha256(z), 'files': [rel]}]


def main():
    if len(sys.argv) < 3:
        print(__doc__ or '사용: make_data_packs.py <자료 폴더> <내보낼 폴더> [시도 코드 …]'); sys.exit(2)
    src_root, out_dir = os.path.expanduser(sys.argv[1]), sys.argv[2]
    sidos = sys.argv[3:] or sorted({m.group(1) for d in os.listdir(src_root) if (m := re.match(r'AL_D010_(\d\d)_\d{8}$', d))})
    stage = os.path.join(out_dir, '_stage')
    os.makedirs(stage, exist_ok=True)
    log('시도', sidos)
    packs, shop_names = [], set()
    for s in sidos:
        packs += building_packs(src_root, s, stage, out_dir)
        if s in SIDO and SIDO[s][0] not in shop_names:   # 광주·전남은 상가정보 한 파일("전남광주")
            shop_names.add(SIDO[s][0])
            packs += shops_pack(src_root, s, stage, out_dir)
    packs += roads_pack(src_root, sidos, stage, out_dir)
    packs += access_pack(src_root, sidos, stage, out_dir)
    packs += population_pack(src_root, stage, out_dir)
    man = {'format': 1, 'made': datetime.date.today().isoformat(), 'sidos': sidos,
           'credit': '국토교통부 GIS건물통합정보 · 소상공인시장진흥공단 상가(상권)정보 · 행정안전부 주민등록 인구 · 전국주차장정보표준데이터(지방자치단체) · © OpenStreetMap contributors (ODbL)',
           'packs': packs}
    with open(os.path.join(out_dir, 'manifest.json'), 'w', encoding='utf-8') as f:
        json.dump(man, f, ensure_ascii=False, indent=1)
    log(f'묶음 {len(packs)}개 · 모두 {sum(p["bytes"] for p in packs)/1e6:.0f} MB → {out_dir}/manifest.json')


if __name__ == '__main__':
    main()
