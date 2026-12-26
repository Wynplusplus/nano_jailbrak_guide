#!/usr/bin/env python3
"""Writes the My Videos list from the media library on a connected iPod.

  make_catalog.py /path/to/ipod [--seasons seasons.json]

Films and TV shows must already be on the iPod (synced with iTunes, Finder or the Apple Devices app).
Reads the library, writes only /Data/Videos/library.txt. Run it again after every sync.

--seasons splits a show yourself when all its episodes sit in one season:
  {"Show name": [["First part", 1, 13], ["Second part", 14, 26]]}
"""
import argparse, json, pathlib, sqlite3, sys, unicodedata
a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
a.add_argument('ipod', type=pathlib.Path); a.add_argument('--seasons', type=pathlib.Path); a = a.parse_args()
db = a.ipod / 'iPod_Control/iTunes/iTunes Library.itlp/Library.itdb'
if not db.is_file(): sys.exit(f'No library found at {db}. Is this the iPod, and has it been synced?')
c = sqlite3.connect(f'{db.resolve().as_uri()}?mode=ro&immutable=1', uri=True)
ext = {'\u2018': "'", '\u2019': "'", '\u201c': '"', '\u201d': '"', '\u2013': '-', '\u2014': '-', '\u2026': '...', '\u00df': 'ss', '\u00f8': 'o', '\u00d8': 'O', '\u00e6': 'ae', '\u00c6': 'AE'}
def clean(s):   # the app's font has plain ASCII only
    s = ''.join(ext.get(x, x) for x in (s or 'Untitled')); s = unicodedata.normalize('NFKD', s)
    s = ''.join(x for x in s if not unicodedata.combining(x)).encode('ascii', 'replace').decode()
    return ' '.join(s.replace('|', '/').split()) or 'Untitled'
def key(t):
    t = clean(t).lower()
    return next((t[len(p):] for p in ('the ', 'a ', 'an ') if t.startswith(p)), t)
arcs = json.loads(a.seasons.read_text()) if a.seasons else {}
out = [f'F|{p & (2**64 - 1):016x}|{clean(t)}|{y or ""}' for p, t, y in sorted(c.execute('select pid,title,year from item where is_movie=1'), key=lambda r: key(r[1]))]
films = len(out); shows = {}
for p, t, n, s, name, e in c.execute('select i.pid,i.title,i.track_number,v.season_number,v.series_name,v.episode_sort_id from item i left join video_info v on v.item_pid=i.pid where i.is_tv_show=1'):
    shows.setdefault(name or 'TV shows', []).append((s or 1, ((e or 0) & 0xffff) or n or 0, clean(t), p & (2**64 - 1)))
eps = 0
for show in sorted(shows, key=key):
    out.append('S|' + clean(show)); rows = sorted(shows[show])
    if show in arcs: parts = [(i, name, [r for r in rows if x <= r[1] <= y]) for i, (name, x, y) in enumerate(arcs[show], 1)]
    else: parts = [(s, 'Episodes', [r for r in rows if r[0] == s]) for s in sorted({r[0] for r in rows})]
    if sum(len(r) for _, _, r in parts) != len(rows): sys.exit(f'{show}: the seasons file leaves out or repeats episodes')
    for n, name, r in parts:
        out.append(f'N|{n}|{clean(name)}'); out += [f'E|{p:016x}|{e}|{t}' for _, e, t, p in r]; eps += len(r)
text = '\n'.join(out) + '\n'
if not films + eps: sys.exit('The library has no films or TV shows.')
if len(out) > 1000 or len(text) > 65000: sys.exit('Too many videos for the app (limit: 1000 lines, 65 KB).')
d = a.ipod / 'Data/Videos'; d.mkdir(parents=True, exist_ok=True); (d / 'library.txt').write_text(text)
print(f'{films} films, {eps} episodes in {len(shows)} shows -> {d / "library.txt"}\nEject the iPod before unplugging it.')
