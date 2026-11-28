"""Transactional game-root DLL install, reference counting and verified restoration.

Backups are never overwritten or deleted. A journal is written before changing a DLL;
an interrupted operation is recovered before the next install/uninstall.
"""
from pathlib import Path
import contextlib
import hashlib
import json
import os
import uuid

PROXY = 'd3dx9_42.dll'
ORIGINAL = 'cprb_original_d3dx9_42.dll'
BACKUP = 'CPRB_runtime_backup'
NAMES = (PROXY, ORIGINAL)

class RuntimeError(Exception): pass

def digest(data): return hashlib.sha256(data).hexdigest()
def key(path): return os.path.normcase(str(Path(path).resolve()))

def atomic(path, data):
    path=Path(path);path.parent.mkdir(parents=True,exist_ok=True)
    pending=path.with_name(uuid.uuid4().hex[:12]+'.tmp')
    try:
        with pending.open('xb') as f:
            f.write(data);f.flush();os.fsync(f.fileno())
        os.replace(pending,path)
    finally:
        if pending.exists(): pending.unlink()

def save(path, obj): atomic(path,(json.dumps(obj,indent=2)+'\n').encode())
def read(path): return json.loads(Path(path).read_text()) if Path(path).exists() else None

@contextlib.contextmanager
def lock(root):
    folder=Path(root)/BACKUP;folder.mkdir(exist_ok=True)
    # OS locks are released even if the installer crashes; no stale PID guessing.
    with (folder/'lock').open('a+b') as f:
        f.seek(0);f.write(b'0');f.flush();f.seek(0)
        try:
            if os.name=='nt':
                import msvcrt
                msvcrt.locking(f.fileno(),msvcrt.LK_NBLCK,1)
            else:
                import fcntl
                fcntl.flock(f,fcntl.LOCK_EX|fcntl.LOCK_NB)
        except OSError as e: raise RuntimeError('Another CPRB runtime operation is running.') from e
        try: yield
        finally:
            f.seek(0)
            if os.name=='nt': msvcrt.locking(f.fileno(),msvcrt.LK_UNLCK,1)
            else: fcntl.flock(f,fcntl.LOCK_UN)

def _safe(root, relative):
    root=Path(root).resolve();p=(root/relative).resolve()
    if not p.is_relative_to(root): raise RuntimeError('Invalid backup path')
    return p

def _verify(root, record):
    for name,expected in record['installed'].items():
        p=_safe(root,name)
        if not p.is_file() or digest(p.read_bytes())!=expected:
            raise RuntimeError('%s changed after installation. No files were replaced; backups are in %s.'
                               % (name,Path(root)/BACKUP))

def _recover(root):
    root=Path(root);folder=root/BACKUP;journal=read(folder/'pending.json')
    if not journal:return
    # Only revert files which still match either the transaction's before or after state.
    for name,entry in journal['files'].items():
        p=_safe(root,name);actual=digest(p.read_bytes()) if p.exists() else None
        if actual not in (entry['before_hash'],entry['after_hash']):
            raise RuntimeError('Interrupted install and externally changed %s; backup retained.'%name)
    payloads={}
    for name,entry in journal['files'].items():
        if entry['before'] is None:payloads[name]=None
        else:
            data=_safe(root,entry['before']).read_bytes()
            if digest(data)!=entry['before_hash']:raise RuntimeError('Damaged transaction backup')
            payloads[name]=data
    for name,data in payloads.items():
        p=_safe(root,name)
        if data is None:
            if p.exists():p.unlink()
        else:
            if not p.exists() or p.read_bytes()!=data:
                atomic(p,data)
    if journal['record'] is None:
        if (folder/'install.json').exists():(folder/'install.json').unlink()
    else:save(folder/'install.json',journal['record'])
    (folder/'pending.json').unlink()

def _transaction(root,payloads,record):
    root=Path(root);folder=root/BACKUP
    generation=folder/'history'/uuid.uuid4().hex;generation.mkdir(parents=True)
    journal={'record':read(folder/'install.json'),'files':{}}
    for name,data in payloads.items():
        if name not in NAMES:raise RuntimeError('Unexpected runtime filename')
        p=_safe(root,name);before=p.read_bytes() if p.exists() else None
        backup=generation/name
        if before is not None:atomic(backup,before)
        journal['files'][name]={'before':str(backup.relative_to(root)) if before is not None else None,
            'before_hash':digest(before) if before is not None else None,
            'after_hash':digest(data) if data is not None else None}
    save(folder/'pending.json',journal)
    try:
        for name,data in payloads.items():
            p=_safe(root,name)
            if data is None:
                if p.exists():p.unlink()
            else:atomic(p,data)
        save(folder/'install.json',record)
        (folder/'pending.json').unlink()
    except BaseException:
        _recover(root)
        raise

def install(root,module,proxy,system_original):
    root=Path(root).resolve();proxy=Path(proxy).read_bytes()
    if not (root/'mb_warband.exe').is_file():raise RuntimeError('Select the folder containing mb_warband.exe.')
    with lock(root):
        _recover(root);folder=root/BACKUP;record=read(folder/'install.json')
        if record and record.get('active'):
            _verify(root,record)
            owners=set(record['modules']);owners.add(key(module));record['modules']=sorted(owners)
            record['installed'][PROXY]=digest(proxy)
            _transaction(root,{PROXY:proxy},record)
            return
        original=(root/PROXY).read_bytes() if (root/PROXY).exists() else Path(system_original).read_bytes()
        if original==proxy or b'cprb_original_d3dx9_42' in original:
            raise RuntimeError('CPRB DLL exists without its install record. Restore the backup first.')
        first=folder/'history'/uuid.uuid4().hex;first.mkdir(parents=True)
        backups={}
        for name in NAMES:
            p=_safe(root,name)
            if p.exists():
                data=p.read_bytes();atomic(first/name,data)
                backups[name]={'path':str((first/name).relative_to(root)),'sha256':digest(data)}
            else:backups[name]=None
        record={'format':1,'active':True,'modules':[key(module)],'originals':backups,
                'installed':{PROXY:digest(proxy),ORIGINAL:digest(original)}}
        _transaction(root,{ORIGINAL:original,PROXY:proxy},record)

def uninstall(root,module):
    root=Path(root).resolve()
    with lock(root):
        _recover(root);record=read(root/BACKUP/'install.json')
        if not record or not record.get('active'):return
        if key(module) not in record['modules']:return
        _verify(root,record)
        record['modules'].remove(key(module))
        if record['modules']:
            save(root/BACKUP/'install.json',record);return
        payloads={}
        for name,backup in record['originals'].items():
            if backup is None:payloads[name]=None
            else:
                data=_safe(root,backup['path']).read_bytes()
                if digest(data)!=backup['sha256']:raise RuntimeError('Original DLL backup is damaged; no files changed.')
                payloads[name]=data
        record['active']=False
        _transaction(root,payloads,record)
