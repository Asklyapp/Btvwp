import struct,subprocess,os,shutil
S=2048
boot=bytearray(open('BOOT.BIN','rb').read()); mbr=bytearray(open('mbr.bin','rb').read())
k=open('KERNEL.BIN','rb').read(); ksec=(len(k)+S-1)//S
def build(out):
    os.makedirs('iso',exist_ok=True)
    open('iso/BOOT.BIN','wb').write(boot); open('iso/KERNEL.BIN','wb').write(k); shutil.copy('README.TXT','iso/README.TXT')
    open('mbr_use.bin','wb').write(mbr)
    subprocess.run(['xorriso','-as','mkisofs','-quiet','-V','BLUEBERRY_OS','-G','mbr_use.bin','-b','BOOT.BIN','-no-emul-boot','-boot-load-size','4','-c','BOOT.CAT','-o',out,'iso'],check=True)
def lbas(out):
    d=open(out,'rb').read(); pvd=d[16*S:17*S]; root=struct.unpack('<I',pvd[158:162])[0]
    res={}; b=d[root*S:root*S+S]; o=0
    while b[o]:
        l=b[o]; ext=struct.unpack('<I',b[o+2:o+6])[0]; nl=b[o+32]; res[b[o+33:o+33+nl].decode().split(';')[0]]=ext; o+=l
    return res,len(d)//S
build('p1.iso'); L,n=lbas('p1.iso'); print(L,n)
struct.pack_into('<I',boot,12,L['KERNEL.BIN']); struct.pack_into('<I',boot,16,ksec)
# MBR: DAP LBA (512B units) of BOOT.BIN, partition size
struct.pack_into('<I',mbr,0x48,L['BOOT.BIN']*4); struct.pack_into('<I',mbr,0x1be+12,n*4)
build('BlueberryOS.iso'); L2,n2=lbas('BlueberryOS.iso'); assert L2==L and n2==n
print('final',L2,n2,'kernel sectors',ksec)
