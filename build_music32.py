import json, pathlib, urllib.parse, urllib.request, subprocess, concurrent.futures, time, html, zipfile, hashlib, shutil
tracks=json.load(open('music32-tracks.json',encoding='utf-8'))
assert len(tracks)==len({t['title'] for t in tracks})==len({t['id'] for t in tracks})==60
root=pathlib.Path('Music32');root.mkdir(exist_ok=True)
downloaded=pathlib.Path('/tmp/source-music32');downloaded.mkdir(exist_ok=True)
base='https://incompetech.com/music/royalty-free/mp3-royaltyfree/'
def expected(t):
 return sum(int(x)*60**i for i,x in enumerate(reversed(t['length'].split(':'))))
def fetch(t):
 key=t['id'];src=downloaded/(key+'.mp3');out=root/(key+'.ogg');url=base+urllib.parse.quote(t['filename'])
 for attempt in range(3):
  try:
   subprocess.run(['curl','-fLsS','--retry','2','--max-time','90',url,'-o',str(src)],check=True)
   length=float(subprocess.check_output(['ffprobe','-v','error','-show_entries','format=duration','-of','default=noprint_wrappers=1:nokey=1',str(src)]))
   assert abs(length-expected(t))<8 and length>130,(key,length,expected(t))
   subprocess.run(['ffmpeg','-nostdin','-v','error','-y','-i',str(src),'-map','0:a:0','-vn','-ac','2','-ar','32000','-c:a','libvorbis','-b:a','48k',str(out)],check=True)
   out_length=float(subprocess.check_output(['ffprobe','-v','error','-show_entries','format=duration','-of','default=noprint_wrappers=1:nokey=1',str(out)]))
   assert abs(length-out_length)<1
   print(key,t['title'],round(out_length,2),out.stat().st_size,flush=True)
   return
  except Exception as e:
   print('retry',key,str(e),flush=True);time.sleep(2)
 raise RuntimeError(key)
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as ex: list(ex.map(fetch,tracks))
assert len(list(root.glob('*.ogg')))==60
rows=[]
for t in tracks:
 title=html.escape(t['title']);src=base+urllib.parse.quote(t['filename']);info='https://incompetech.com/music/royalty-free/index.html?isrc='+t['isrc']
 rows.append(f"<li><b>{html.escape(t['id'])}</b> — <a href='{html.escape(info)}'>{title}</a> — Kevin MacLeod (incompetech.com), <a href='https://creativecommons.org/licenses/by/4.0/'>CC BY 4.0</a>. <a href='{html.escape(src)}'>Оригинальная запись</a></li>")
(root/'MusicCredits.html').write_text("<!doctype html><html lang='ru'><meta charset='utf-8'><title>MURADIUM — Музыка и лицензии</title><style>body{font:18px system-ui;max-width:980px;margin:40px auto;padding:20px;line-height:1.55}li{margin:8px 0}</style><h1>Музыка MURADIUM</h1><p>Все 60 записей — Kevin MacLeod (incompetech.com), Creative Commons Attribution 4.0 International. Файлы преобразованы из MP3 в Ogg Vorbis, без удаления музыкальных фрагментов. Авторские права на исходные произведения и записи остаются у правообладателей. Лицензия на музыку не ограничивается лицензией на игру.</p><p><a href='https://creativecommons.org/licenses/by/4.0/legalcode'>Полный текст лицензии</a> · <a href='https://incompetech.com/music/royalty-free/licenses/'>Лицензии автора</a></p><ol>"+''.join(rows)+"</ol></html>",encoding='utf-8')
(root/'tracks.json').write_text(json.dumps(tracks,ensure_ascii=False,indent=2),encoding='utf-8')
with zipfile.ZipFile('music32.zip','w',zipfile.ZIP_STORED) as z:
 for p in root.iterdir():z.write(p,'StenaKidalka_Data/StreamingAssets/Music32/'+p.name)
assert pathlib.Path('music32.zip').stat().st_size<87_000_000, 'music plus 16MB code could exceed GitHub file limit'
print('Music archive',pathlib.Path('music32.zip').stat().st_size,hashlib.sha256(pathlib.Path('music32.zip').read_bytes()).hexdigest())
