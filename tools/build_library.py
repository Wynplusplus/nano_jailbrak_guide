#!/usr/bin/env python3
"""EXPERIMENTAL: puts videos on the iPod from Linux by writing its media library directly.

  build_library.py IPOD_ROOT USB_SERIAL MEDIA.json TEMPLATE_DIR LIBHASHAB.so

REPLACES the library on the iPod: music and videos that are not in MEDIA.json disappear from it.
See docs/videos.md for how to get each argument. Needs ffprobe.

MEDIA.json: [{"file": "sintel", "path": "/videos/sintel.mp4", "title": "Sintel", "year": 2010},
             {"file": "show01", "path": "/videos/show01.mp4", "title": "Pilot", "show": "My Show", "season": 1, "episode": 1}]
"file" is a short unique name (letters and digits, at most 20). Keep it the same when you run this again.
"""
import ctypes,hashlib,json,os,shutil,sqlite3,subprocess,sys,tempfile,time
if len(sys.argv)!=6: sys.exit(__doc__)
root,serial,mj,T,LIB=sys.argv[1:]; T=T.rstrip('/')+'/'; LIB=os.path.abspath(LIB)
media=json.load(open(mj)); ALL=sorted(media,key=lambda m:(m.get('show','~'),m.get('season',1),m.get('episode',0),m['file']))
assert len({m['file'].upper() for m in media})==len(media) and all(m['file'].isalnum() or m['file'].replace('_','').isalnum() for m in media) and all(len(m['file'])<=20 for m in media),'"file" names must be unique, short and plain'
if len(serial)!=16: sys.exit('USB_SERIAL must be the 16-digit serial the iPod reports over USB')
LOC={m['file']:f"F{i%50:02}/{m['file'].upper()}.mp4" for i,m in enumerate(ALL)}; NOW=int(time.time())-978307200
def pid(s): return int.from_bytes(hashlib.sha256(('nano:'+s).encode()).digest()[:8],'little',signed=True) or 1
def key(t):
    t=t.lower()
    for a in('the ','a ','an '):
        if t.startswith(a): return t[len(a):]
    return t
def probe(p):
    j=json.loads(subprocess.check_output(['ffprobe','-v','error','-show_streams','-show_format','-of','json',p]))
    v,=[s for s in j['streams'] if s['codec_type']=='video']; a,=[s for s in j['streams'] if s['codec_type']=='audio']
    n,d=map(int,v['r_frame_rate'].split('/')); return j,v,a,n/d
tmp=tempfile.mkdtemp(); dbs={}
for n in('Library','Locations','Dynamic','Extras','Genius'):
    shutil.copyfile(T+n+'.itdb',f'{tmp}/{n}.itdb'); os.chmod(f'{tmp}/{n}.itdb',0o644); dbs[n]=sqlite3.connect(f'{tmp}/{n}.itdb',isolation_level=None); dbs[n].execute('pragma journal_mode=delete')
L,Lo,Dy=dbs['Library'],dbs['Locations'],dbs['Dynamic']
def ins(db,t,**k): db.execute(f"insert into {t} ({','.join(k)}) values ({','.join('?'*len(k))})",list(k.values()))
L.row_factory=sqlite3.Row
r=L.execute('select * from item where is_music_video=1 or is_movie=1 or is_tv_show=1').fetchone(); v=L.execute('select * from video_characteristics').fetchone()
if not r or not v: sys.exit('The template library must contain at least one video synced by iTunes.')
tmpl=dict(r)
vch=dict(L.execute('select * from video_characteristics').fetchone())
alb=dict(L.execute("select * from album where is_unknown=1").fetchone()); art=dict(L.execute("select * from artist where is_unknown=1").fetchone()); tart=dict(L.execute("select * from track_artist where is_unknown=1").fetchone())
prim=L.execute('select pid from container where coalesce(distinguished_kind,0)=0').fetchone()[0]
for d in(L,Lo,Dy): d.execute('begin')
for t in('item','avformat_info','video_info','video_characteristics','item_to_container','album','artist','track_artist'): L.execute(f'delete from {t}')
L.execute('delete from genre_map where is_unknown is not 1'); L.execute('update genre_map set has_music=0,artist_count_calc=0,album_count_calc=0,album_artist_count_calc=0')
Lo.execute('delete from location'); Dy.execute('delete from item_stats')
order={m['file']:(i+1)*100 for i,m in enumerate(sorted(media,key=lambda m:key(m['title'])))}
shows=sorted({(m['show'],m.get('season',1)) for m in media if 'show' in m}); movies=[m for m in media if 'show' not in m]
ins(L,'artist',**{**art,'has_music_videos':0,'album_count':1 if movies else 0}); ins(L,'track_artist',**{**tart,'has_music_videos':0,'album_count':1 if movies else 0})
ins(L,'album',**{**alb,'has_music_videos':0,'has_movies':1,'item_count':len(movies)})
S={}
names=sorted({s for s,_ in shows})
for i,(s,n) in enumerate(shows,1):
    ai=names.index(s)+1; S[s,n]=(pid('artist'+s),pid('album'+s+(str(n) if n>1 else '')),10+ai,i*100,ai*100); a,b,ta,o,ao=S[s,n]; an=f'{s}, Season {n}'; cnt=sum((m.get('show'),m.get('season',1))==(s,n) for m in media); first=n==min(k for q,k in shows if q==s); seasons=sum(q==s for q,_ in shows)
    if first: ins(L,'artist',**{**art,'pid':a,'name':s,'sort_name':s,'name_order':ao,'album_count':seasons,'is_unknown':0,'has_music_videos':0})
    if first: ins(L,'track_artist',**{**tart,'pid':ta,'name':s,'sort_name':s,'name_order':ao,'album_count':seasons,'is_unknown':0,'has_music_videos':0})
    ins(L,'album',**{**alb,'pid':b,'artist_pid':a,'name':an,'sort_name':an,'name_order':o,'sort_order':o,'artist_order':ao,'is_unknown':0,'has_music_videos':0,'season_number':n,'item_count':cnt,'artwork_item_pid':0})
total=0
for i,m in enumerate(sorted(media,key=lambda m:(m.get('show','~'),m.get('season',1),m.get('episode',0),key(m['title'])))):
    p=pid(m['file']); loc=LOC[m['file']]; f=f'{root}/iPod_Control/Music/{loc}'
    os.makedirs(os.path.dirname(f),exist_ok=True)
    if not os.path.exists(f) or os.path.getsize(f)!=os.path.getsize(m['path']): shutil.copyfile(m['path'],f)
    print('copied',m['title'],flush=True)
    j,v,a,fps=probe(f); size=os.path.getsize(f); total+=size; tv='show' in m; ms=round(float(j['format']['duration'])*1000); br=int(j['format']['bit_rate'])//1000
    it={**tmpl,'pid':p,'media_kind':64 if tv else 2,'is_music_video':0,'is_movie':int(not tv),'is_tv_show':int(tv),'date_modified':NOW,'year':m.get('year',0),'remember_bookmark':1,'exclude_from_shuffle':1,
        'artwork_status':0,'artwork_cache_id':0,'total_time_ms':float(ms),'title':m['title'],'sort_title':key(m['title']),'title_order':order[m['file']],'physical_order':i}
    if tv:
        sn=m.get('season',1); A,B,TA,o,ao=S[m['show'],sn]; an=f"{m['show']}, Season {sn}"
        it.update(artist_pid=A,album_pid=B,track_artist_pid=TA,artist=m['show'],album=an,album_artist=m['show'],sort_artist=m['show'],sort_album=an,sort_album_artist=m['show'],artist_order=ao,album_order=o,album_artist_order=ao,series_name_order=ao,track_number=m['episode'],track_count=sum((x.get('show'),x.get('season',1))==(m['show'],sn) for x in media))
    else: it.update(artist_order=4294967295,album_order=4294967295,album_artist_order=4294967295)
    ins(L,'item',**it)
    ins(L,'avformat_info',item_pid=p,sub_id=0,audio_format=502,bit_rate=int(a['bit_rate'])//1000,channels=0,sample_rate=0.0,duration=0,gapless_heuristic_info=0,gapless_encoding_delay=0,gapless_encoding_drain=0,gapless_last_frame_resynch=0,analysis_inhibit_flags=0,audio_fingerprint=0,volume_normalization_energy=0)
    vi=dict(item_pid=p,has_alternate_audio=0,has_subtitles=0,characteristics_valid=1,has_closed_captions=0,is_self_contained=1,is_compressed=0,is_anamorphic=0,is_hd=0,season_number=sn if tv else 0,audio_language=0,audio_track_index=0,audio_track_id=0,subtitle_language=0,subtitle_track_index=0,subtitle_track_id=0,episode_sort_id=0)
    if tv: vi.update(series_name=m['show'],sort_series_name=m['show'],episode_id=str(m['episode']),episode_sort_id=sn<<16|m['episode'])
    ins(L,'video_info',**vi)
    vb=int(v['bit_rate'])//1000
    ins(L,'video_characteristics',**{**vch,'item_pid':p,'height':v['height'],'width':v['width'],'frame_rate':round(fps,3),'bit_rate':vb,'peak_bit_rate':vb,'profile':100,'level':v['level']})
    ins(L,'item_to_container',item_pid=p,container_pid=prim,physical_order=i)
    ins(Lo,'location',item_pid=p,sub_id=0,base_location_id=1,location_type=1179208773,location=loc,extension=1297101856,kind_id=2,date_created=NOW,file_size=size)
    ins(Dy,'item_stats',item_pid=p)
for k,w in((66,'coalesce(distinguished_kind,0)=0'),(66,'distinguished_kind=1'),(2,'distinguished_kind=2'),(64,'distinguished_kind=3'),(0,'distinguished_kind=4')): L.execute(f'update container set media_kinds=?,date_modified=? where {w}',(k,NOW))
L.execute("update track_size_calc set size=case kind when 'video' then ? else 0 end",(total,))
os.sync()
for n,d in dbs.items():
    if d.in_transaction: d.execute('commit')
    d.execute('vacuum'); assert d.execute('pragma integrity_check').fetchone()[0]=='ok'; d.close(); assert not os.path.exists(f'{tmp}/{n}.itdb-journal')
b=open(f'{tmp}/Locations.itdb','rb').read(); assert len(b)%1024==0 and int.from_bytes(b[16:18],'big')==1024
dig=b''.join(hashlib.sha1(b[i:i+1024]).digest() for i in range(0,len(b),1024)); fin=hashlib.sha1(dig).digest()
sig=ctypes.create_string_buffer(57); u=bytes.fromhex(serial); assert len(u)==8
ctypes.CDLL(LIB).calcHashAB(sig,fin,u,os.urandom(23)); assert any(sig.raw)
open(f'{tmp}/Locations.itdb.cbk','wb').write(sig.raw+fin+dig)
out=f'{root}/iPod_Control/iTunes/iTunes Library.itlp'; os.makedirs(out,exist_ok=True)
for n in sorted(os.listdir(tmp)):
    shutil.copyfile(f'{tmp}/{n}',f'{out}/{n}'); assert open(f'{tmp}/{n}','rb').read()==open(f'{out}/{n}','rb').read()
shutil.rmtree(tmp); print(f'library written: {len(media)} videos, {total/1e9:.2f} GB')
