import lzma,hashlib,urllib.request,subprocess,re,os,sys,concurrent.futures as c
B='https://deb.debian.org/debian/'
def fetch(u): return urllib.request.urlopen(u,timeout=40).read()
rel=fetch(B+'dists/trixie/InRelease').decode()
raw=fetch(B+'dists/trixie/main/binary-arm64/Packages.xz')
assert hashlib.sha256(raw).hexdigest()==re.search(r' ([0-9a-f]{64})\s+\d+ main/binary-arm64/Packages\.xz',rel).group(1)
idx={};prov={}
for s in lzma.decompress(raw).decode().split('\n\n'):
    d=dict(l.split(': ',1) for l in s.split('\n') if ': ' in l and l[0]!=' ')
    if d:
        idx[d['Package']]=d
        for p in d.get('Provides','').split(','): prov.setdefault(p.split('(')[0].strip(),d['Package'])
todo='''libc6-dev libgcc-14-dev libstdc++-14-dev zlib1g-dev libzstd-dev libexpat1-dev libdrm-dev libudev-dev libvulkan-dev libglvnd-dev
libx11-dev libx11-xcb-dev libxext-dev libxfixes-dev libxshmfence-dev libxxf86vm-dev libxrandr-dev libxcb1-dev libxcb-dri3-dev libxcb-present-dev
libxcb-sync-dev libxcb-shm0-dev libxcb-randr0-dev libxcb-xfixes0-dev libxcb-glx0-dev libxcb-dri2-0-dev libxcb-keysyms1-dev'''.split()
want=[]
while todo:
    p=todo.pop(); p=p if p in idx else prov.get(p)
    if not p or p in want or not re.match(r'lib|linux-libc|x11proto|xorg-sgml|xtrans|zlib',p): continue
    want.append(p)
    todo+=[re.split(r'[ (:|]',x.strip())[0] for x in idx[p].get('Depends','').split(',') if x.strip()]
def get(p):
    d=idx[p]; f=f'debs/{p}.deb'
    b=fetch(B+d['Filename']); assert hashlib.sha256(b).hexdigest()==d['SHA256'],p
    open(f,'wb').write(b); return f"{p} {d['Version']}"
r=list(c.ThreadPoolExecutor(8).map(get,want)); open('libs.txt','w').write('\n'.join(sorted(r))+'\n'); print(len(r),'packages, all checksums match')
for p in want: subprocess.run(f'ar p debs/{p}.deb $(ar t debs/{p}.deb | grep ^data) | bsdtar -xf - -C sysroot',shell=True,check=True)
