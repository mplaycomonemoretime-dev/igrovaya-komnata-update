import json, hashlib, pathlib, subprocess, wave, zipfile, shutil
from piper import PiperVoice
from kokoro import KPipeline
import soundfile as sf
import torch
torch.set_num_threads(2)
pipeline=KPipeline(lang_code='a')
manifest=json.load(open('english32-phrases.json',encoding='utf-8'))
root=pathlib.Path('English33');root.mkdir(exist_ok=True)
for text in manifest['en']:
 key=hashlib.md5(text.encode('utf-8')).hexdigest()[:10]
 chunks=[audio.cpu().numpy() for _,_,audio in pipeline(text,voice='af_heart',speed=0.94)]
 import numpy as np
 assert chunks
 sf.write('/tmp/voice32.wav',np.concatenate(chunks),24000)
 subprocess.run(['ffmpeg','-nostdin','-v','error','-y','-i','/tmp/voice32.wav','-c:a','libvorbis','-q:a','5',str(root/(key+'.ogg'))],check=True)
print('English',len(manifest['en']),flush=True)
for lang,model,rel in [('ru','ru_RU-natasha-medium','ru/ru_RU/natasha/medium')]:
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
(root/'README.txt').write_text('Offline generated speech: Kokoro-82M, af_heart, Apache-2.0 (https://huggingface.co/hexgrad/Kokoro-82M); Piper ru_RU-natasha-medium, SOVA-TTS Natasha dataset CC BY 4.0 (http://dataset.sova.ai/SOVA-TTS/natasha). Models not distributed. Russian model card included.',encoding='utf-8')
with zipfile.ZipFile('english33.zip','w',zipfile.ZIP_DEFLATED) as z:
 for p in root.iterdir():z.write(p,'StenaKidalka_Data/StreamingAssets/English33/'+p.name)
print('Verified',len(expected),'audio files',pathlib.Path('english33.zip').stat().st_size,flush=True)
