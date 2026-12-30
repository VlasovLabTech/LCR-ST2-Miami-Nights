"""Offline reproducible GNU Arm build. Does not read the OEM firmware or any device."""
import argparse, hashlib, json, os, struct, subprocess as sp
from pathlib import Path

HERE = Path(__file__).resolve().parent
os.chdir(HERE)
os.environ['SOURCE_DATE_EPOCH']='0'
os.environ['LC_ALL']='C'
prefix='arm-none-eabi-'
def run(tool,*args):
    return sp.check_output([prefix+tool,*args],text=True).strip()

def make(out,vid,pid,lab):
    out.mkdir(exist_ok=True,parents=True)
    flags=['-mcpu=cortex-m4','-mthumb','-mfpu=fpv4-sp-d16','-mfloat-abi=hard',
           '-std=gnu11','-Os','-fno-math-errno','-ffunction-sections','-fdata-sections',
           '-fno-strict-aliasing','-fstack-usage','-finput-charset=UTF-8','-fexec-charset=UTF-8',
           '-Wall','-Wextra','-Werror=implicit-function-declaration','-Werror=return-type',
           '-Werror=incompatible-pointer-types','-I.','-Iassets',
           f'-DST2_VID={vid}',f'-DST2_PID={pid}',f'-DJ1_LAB={lab}']
    objects=[]
    for folder in ('.','hal','meter','ui'):
        for src in sorted(Path(folder).glob('*.c')):
            if src.stem.startswith(('test','check','fixture')):continue
            obj=out/(folder.strip('.')+'_'+src.stem+'.o')
            run('gcc',*flags,'-c',src,'-o',obj)
            objects.append(obj)
    elf=out/'ST210RC3.elf'
    binary=out/'ST210RC3.BIN'
    run('gcc',*flags,'-nostartfiles','--specs=nano.specs','--specs=nosys.specs',
        '-Tst2.ld',f'-Wl,--gc-sections,--build-id=none,-Map={out}/ST210RC3.map',
        *objects,'-Wl,--start-group','-lm','-lc','-lgcc','-lnosys','-Wl,--end-group','-o',elf)
    run('objcopy','-O','binary','--gap-fill=0xff',elf,binary)
    raw=binary.read_bytes()
    if len(raw)%4: raw=raw.ljust((len(raw)+3)&~3,b'\xff');binary.write_bytes(raw)
    nm=run('nm','-n',elf)
    (out/'symbols.txt').write_text(nm+'\n',encoding='utf8')
    sym={t[2]:int(t[0],16) for line in nm.splitlines() if len(t:=line.split())==3}
    assert sym['vectors']==0x08008000 and 480<len(raw)<=220*1024
    vec=struct.unpack_from('<120I',raw)
    assert vec[0]==0x2000be08 and vec[1]==sym['Reset_Handler']+1
    assert vec[27]==sym['DMA1_Channel1_IRQHandler']+1
    assert all(v&1 and 0x8008000<v<0x8008000+len(raw) for v in vec[1:])
    assert not any(n in nm for n in ('pvPortMalloc','xTaskCreate','vTaskDelay','_sbrk','_malloc_r'))
    digest=hashlib.sha256(raw).hexdigest()
    constants={t[1]:int(t[2]) for line in Path('version.h').read_text().splitlines()
               if len(t:=line.split())==3 and t[1] in ('ST2_MAJOR','ST2_MINOR','ST2_PATCH')}
    version='{ST2_MAJOR}.{ST2_MINOR}.{ST2_PATCH} RC3'.format(**constants)
    revision=next(int(s.split()[2],0) for s in Path('version.h').read_text().splitlines() if s.startswith('#define ST2_BCD '))
    assert version.upper().encode()+b'\0' in raw
    badge=next(line.split()[2].strip('"') for line in Path('version.h').read_text().splitlines() if line.startswith('#define ST2_BADGE '))
    assert ('V'+badge).encode()+b'\0' in raw
    info=dict(version=version,lab='AB'[lab-1],badge='V'+badge,usb_release=f'{revision:04x}',compiler=run('gcc','--version').splitlines()[0],
        usb=f'{vid:04x}:{pid:04x}',sha256=digest,bytes=len(raw),flash_free=220*1024-len(raw),
        ram_static=sym['_end']-0x20000000,stack_space=sym['_stack']-sym['_end'],
        reset=hex(vec[1]),app_base='0x08008000',settings=['0x0803f000','0x0803f800'])
    (out/'manifest.json').write_text(json.dumps(info,indent=2)+'\n',encoding='ascii')
    (out/'ST210RC3.sha256').write_text(digest+'  ST210RC3.BIN\n',encoding='ascii')
    print(run('size',elf))
    print(json.dumps(info,indent=2))
    return raw

if __name__=='__main__':
    if not __debug__:raise SystemExit('Run with assertions enabled')
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--usb-id',default='1209:0001',help='assigned VID:PID in hex. Default only for private tests')
    p.add_argument('--public',action='store_true',help='refuse shared test identifier')
    p.add_argument('--repeat',action='store_true',help='independent rebuild and byte comparison')
    a=p.parse_args()
    vid,pid=(int(x,16) for x in a.usb_id.split(':'))
    if not (0<vid<65535 and 0<pid<65535) or (a.public and (vid,pid)==(0x1209,1)):
        p.error('supply a valid assigned USB identifier')
    lab=2  # Guard needs the J1 slot.
    if (vid,pid)==(0x1209,1):
        print('TEST ONLY: 1209:0001 is shared, not unique. Do not distribute devices with it.')
    raw=make(Path('build'),vid,pid,lab)
    if a.repeat:
        import tempfile
        with tempfile.TemporaryDirectory(dir='build') as d:
            assert raw==make(Path(d),vid,pid,lab)
        print('PASS byte-identical independent builds')
