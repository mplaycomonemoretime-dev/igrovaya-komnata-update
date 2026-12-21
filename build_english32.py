import json, hashlib, pathlib, subprocess, wave, zipfile, shutil
from piper import PiperVoice
manifest=json.load(open('english32-phrases.json',encoding='utf-8'))
root=pathlib.Path('English32');root.mkdir(exist_ok=True)
for lang,model,rel in [('en','en_US-ljspeech-medium','en/en_US/ljspeech/medium'),('ru','ru_RU-denis-medium','ru/ru_RU/denis/medium')]:
 base='https://huggingface.co/rhasspy/piper-voices/resolve/main/'+rel+'/'
 for f in [model+'.onnx',model+'.onnx.json','MODEL_CARD']:
  dest=f if f!='MODEL_CARD' else lang+'-MODEL_CARD.txt'
  subprocess.run(['curl','-fLsS','--retry','3','--max-time','180',base+f,'-o',dest],check=True)
  if f=='MODEL_CARD':shutil.copy(dest,root/dest)
 voice=PiperVoice.load(model+'.onnx')
 for text in manifest[lang]:
  key=hashlib.md5(text.encode('utf-8')).hexdigest()[:10]
  output=root/(key+'.ogg')
  with wave.open('/tmp/voice32.wav','wb') as f:voice.synthesize_wav(text,f)
  subprocess.run(['ffmpeg','-nostdin','-v','error','-y','-i','/tmp/voice32.wav','-c:a','libvorbis','-q:a','3',str(output)],check=True)
  assert output.stat().st_size>1000
 print(lang,len(manifest[lang]),flush=True)
expected={hashlib.md5(t.encode()).hexdigest()[:10]+'.ogg' for a in manifest.values() for t in a}
assert {p.name for p in root.glob('*.ogg')}==expected
(root/'README.txt').write_text('Offline generated speech: Piper, en_US-ljspeech-medium (public-domain LJ Speech dataset), ru_RU-denis-medium (CC0 dataset). Models not distributed. Model cards included.',encoding='utf-8')
with zipfile.ZipFile('english32.zip','w',zipfile.ZIP_DEFLATED) as z:
 for p in root.iterdir():z.write(p,'StenaKidalka_Data/StreamingAssets/English32/'+p.name)
print('Verified',len(expected),'audio files',pathlib.Path('english32.zip').stat().st_size,flush=True)
