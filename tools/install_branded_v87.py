import sys,json,hashlib,secrets,time,tempfile,zipfile,struct,os
from pathlib import Path
sys.path.insert(0,'/home/sophie/.cache/nier-vita/agent-standard-2026.08/vita-agent-use-main/client')
from vita_agent import parser,load_config,connection_options
from vita_client import VitaClient,private_json
from upload import upload
root=Path('/mnt/k/Platinum Vita');out=root/'local-data/reports/menu-v87';package=root/'local-data/candidate-v87-branded-vita.vpk';info=json.loads((out/'candidate-v87.json').read_text())
def sha(b):return hashlib.sha256(b).hexdigest()
assert sha(package.read_bytes())==info['vpk_sha256']
with zipfile.ZipFile(package) as z:
 sys.path.insert(0,str(root/'tools'))
 from vpk_members import validate_members, ART_MEMBERS
 members=validate_members(z)
 assert set(z.namelist())=={'eboot.bin','sce_sys/param.sfo',*ART_MEMBERS}
 for name in ART_MEMBERS:
  assert z.read(name)==(root/'runtime/branding'/name).read_bytes()
 assert all(sha(z.read(i))==info['members'][i.filename] for i in members)
 data=z.read('sce_sys/param.sfo');_,keys,values,count=struct.unpack_from('<4s4xIII',data)
 titles=[]
 for i in range(count):
  k,kind,size,cap,v=struct.unpack_from('<HHIII',data,20+16*i)
  if data[keys+k:data.index(b'\0',keys+k)]==b'TITLE_ID':titles.append(data[values+v:values+v+size].rstrip(b'\0').decode())
 assert titles==['VITANUM01']
 assert sha(z.read('eboot.bin'))==info['eboot_sha256']
if '--verify-only' in sys.argv:
 print('Verified branded VITANUM01 package, title ID, executable and five artwork files.')
 sys.exit(0)
remote='ux0:temp/vitanum-v87-'+info['vpk_sha256'][:8]+'.vpk';record=out/'install-v87.json'
previous=json.loads(record.read_text()) if record.exists() else None
if previous: assert previous['state'] in ('prepared','uploaded'), 'Inspect saved install status before resuming'
receipt={'title_id':'VITANUM01','operation_id':secrets.token_hex(16),'staging_path':remote,'package_sha256':info['vpk_sha256'],'state':'prepared','auto_launch':False}
if previous:
 assert previous['staging_path']==remote and previous['package_sha256']==info['vpk_sha256']
 receipt=previous
def save():record.write_text(json.dumps(receipt,indent=2)+'\n')
def ok(reply):
 assert reply.get('status')=='ok',reply
 return reply['result']
def contains_title(o):
 if isinstance(o,str):return o=='VITANUM01'
 if isinstance(o,dict):return any(contains_title(v) for v in o.values())
 if isinstance(o,list):return any(contains_title(v) for v in o)
 return False
save();opt=parser().parse_args(['call','system.snapshot']);load_config(opt)
c=VitaClient(private_json(opt.credentials or opt.device_dir/'pc/credentials.json'),opt.state or opt.device_dir/'pc/state.json',timeout=15,retry_disconnect=True,manage_screen=False,**connection_options(opt))
c.credentials_path=opt.credentials or opt.device_dir/'pc/credentials.json'
c.recovery_window=20
try:
 running=ok(c.call('app.running'))
 if contains_title(running):
  receipt['waiting_for_saved_session']=True;save()
  print('VITAnum is still running. Save/close, or explicitly allow closing before installing. No application was closed or changed.',flush=True)
  raise SystemExit(20)
 with tempfile.TemporaryDirectory(prefix='vitanum-install-verify-') as td:
  tmp=Path(td);c.download('ux0:data/VITAnum/save.bin',tmp/'save-before.bin',live=True)
  before_hash=sha((tmp/'save-before.bin').read_bytes())
  if 'save_sha256_before' in receipt: assert receipt['save_sha256_before']==before_hash, 'Save changed since the first install attempt'
  receipt['save_sha256_before']=before_hash;save()
  device_installed=receipt.get('install_status',{}).get('state')=='installed'
  if device_installed:
   state=receipt['install_status']
   assert state.get('native_result',state.get('code'))==0 and state.get('title_id')=='VITANUM01'
   print('Resuming installed-file verification.',flush=True)
  else:
   print('Uploading verified v87 package.',flush=True)
   result=upload(c,package,remote,out/'install-v87-upload-state.json',False,'',True)
   receipt['upload_result']=result;receipt['state']='uploaded';save()
   print('Upload committed; installing VITANUM01.',flush=True)
   state=ok(c.call('app.install',{'operation_id':receipt['operation_id'],'path':remote,'yes':True}))
   deadline=time.monotonic()+150
   while state.get('state')=='running' or state.get('running'):
    if time.monotonic()>deadline:
     receipt['state']='install_unconfirmed';receipt['install_status']=state;save();raise TimeoutError('Poll saved installation operation ID; do not relaunch or start a duplicate install.')
    time.sleep(1);state=ok(c.call('app.install.status',{'operation_id':receipt['operation_id']}))
   receipt['install_status']=state;save()
   assert state.get('state')=='installed' and state.get('native_result',state.get('code'))==0 and state.get('title_id')=='VITANUM01',state
  c.download('ux0:app/VITANUM01/eboot.bin',tmp/'installed-eboot.bin',live=True)
  receipt['installed_eboot_sha256']=sha((tmp/'installed-eboot.bin').read_bytes());receipt['installed_eboot_bytes']=(tmp/'installed-eboot.bin').stat().st_size
  assert receipt['installed_eboot_sha256']==info['eboot_sha256'],'Installed executable does not match v87'
  for name in sorted(ART_MEMBERS):
   installed=tmp/('installed-'+Path(name).name)
   c.download('ux0:app/VITANUM01/'+name,installed,live=True)
   assert sha(installed.read_bytes())==info['members'][name],name
  receipt['installed_artwork_verified']=True
  c.download('ux0:data/VITAnum/save.bin',tmp/'save-after.bin',live=True)
  receipt['save_sha256_after']=sha((tmp/'save-after.bin').read_bytes());assert receipt['save_sha256_before']==receipt['save_sha256_after'],'Save changed during installation'
  receipt['state']='installed_verified';save();print('Installed executable matches v87; save hash unchanged.',flush=True)
  trash=ok(c.call('fs.trash',{'operation_id':secrets.token_hex(16),'path':remote,'yes':True}));receipt['staging_trash']=trash
  receipt['state']='complete';save()
  info['installed_to_vita']=True;info['installed_eboot_verified']=True;info['save_unchanged_verified']=True;(out/'candidate-v87.json').write_text(json.dumps(info,indent=2)+'\n')
  print('v87 installed and verified. Staged VPK trashed. VITAnum was not launched.',flush=True)
finally:c.close()
