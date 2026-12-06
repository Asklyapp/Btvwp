# checks that the J4 image can be dd'ed over the stock kernel: zImage magic, DTB offset word, size limit
import sys,struct
f=sys.argv[1]; dtb=int(sys.argv[2],0); d=open(f,'rb').read()
m,s,e=struct.unpack_from('<III',d,0x24)
assert m==0x016f2818,'zImage magic missing'
assert e==dtb,'DTB offset word is %x, need %x'%(e,dtb)
assert len(d)<=dtb,'image %d bytes is bigger than the stock zImage (%d)'%(len(d),dtb)
assert d[0:4]==bytes.fromhex('0b0000ea') or (d[3]==0xea),'first instruction must be a branch'
print('j4check OK: %d bytes, limit %d'%(len(d),dtb))
