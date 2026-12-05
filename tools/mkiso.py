# Blueberry OS ISO builder - pure Python (no xorriso needed).
# Makes a hybrid image: MBR (for disk/USB boot) + El Torito (for CD boot) + ISO9660.
import struct, datetime
S = 2048
boot = bytearray(open('BOOT.BIN', 'rb').read())
mbr = bytearray(open('mbr.bin', 'rb').read())
kern = open('KERNEL.BIN', 'rb').read()
readme = open('README.TXT', 'rb').read()

def sec(n): return (n + S - 1) // S
def both32(v): return struct.pack('<I', v) + struct.pack('>I', v)
def both16(v): return struct.pack('<H', v) + struct.pack('>H', v)
def pad(b, n, c=b' '): return (b + c * n)[:n]
now = datetime.datetime.utcnow()
d7 = bytes([now.year - 1900, now.month, now.day, now.hour, now.minute, now.second, 0])
d17 = now.strftime('%Y%m%d%H%M%S').encode() + b'00' + b'\x00'

def dirrec(name, extent, size, isdir):
    nl = len(name); l = 33 + nl; l += l & 1
    r = bytearray(l)
    r[0] = l; r[2:10] = both32(extent); r[10:18] = both32(size); r[18:25] = d7
    r[25] = 2 if isdir else 0; r[28:32] = both16(1); r[32] = nl; r[33:33 + nl] = name
    return bytes(r)

# layout (in 2048-byte sectors)
L_PVD, L_BR, L_TERM, L_PTL, L_PTM, L_ROOT, L_CAT = 16, 17, 18, 19, 20, 21, 22
L_BOOT = 23
L_KERN = L_BOOT + sec(len(boot))
L_README = L_KERN + sec(len(kern))
TOTAL = L_README + sec(len(readme))

boot_img = bytearray(boot)
struct.pack_into('<I', boot_img, 12, L_KERN)        # kernel LBA (2048-byte sectors)
struct.pack_into('<I', boot_img, 16, sec(len(kern)))  # kernel sector count
struct.pack_into('<I', mbr, 0x48, L_BOOT * 4)       # DAP: BOOT.BIN LBA in 512-byte units
struct.pack_into('<I', mbr, 0x1be + 12, TOTAL * 4)  # partition size in 512-byte units

img = bytearray(TOTAL * S)
img[0:len(mbr)] = mbr

# root directory (names sorted)
files = [(b'BOOT.BIN;1', L_BOOT, len(boot_img)), (b'BOOT.CAT;1', L_CAT, S),
         (b'KERNEL.BIN;1', L_KERN, len(kern)), (b'README.TXT;1', L_README, len(readme))]
root = dirrec(b'\x00', L_ROOT, S, True) + dirrec(b'\x01', L_ROOT, S, True)
for n, e, z in files: root += dirrec(n, e, z, False)
assert len(root) <= S
img[L_ROOT * S:L_ROOT * S + len(root)] = root

# path tables (root only)
ptl = struct.pack('<BBIH', 1, 0, L_ROOT, 1) + b'\x00\x00'
ptm = struct.pack('>BBIH', 1, 0, L_ROOT, 1) + b'\x00\x00'
img[L_PTL * S:L_PTL * S + len(ptl)] = ptl
img[L_PTM * S:L_PTM * S + len(ptm)] = ptm

# primary volume descriptor
p = bytearray(S)
p[0] = 1; p[1:6] = b'CD001'; p[6] = 1
p[8:40] = pad(b'', 32); p[40:72] = pad(b'BLUEBERRY_OS', 32)
p[80:88] = both32(TOTAL); p[120:124] = both16(1); p[124:128] = both16(1); p[128:132] = both16(S)
p[132:140] = both32(len(ptl)); p[140:144] = struct.pack('<I', L_PTL); p[148:152] = struct.pack('>I', L_PTM)
p[156:190] = dirrec(b'\x00', L_ROOT, S, True)[:34]
p[190:318] = pad(b'', 128); p[318:446] = pad(b'', 128); p[446:574] = pad(b'', 128)
p[574:702] = pad(b'BLUEBERRY OS', 128)
p[702:739] = pad(b'', 37); p[739:776] = pad(b'', 37); p[776:813] = pad(b'', 37)
p[813:830] = d17; p[830:847] = d17; p[847:864] = b'0' * 16 + b'\x00'; p[864:881] = d17
p[881] = 1
img[L_PVD * S:(L_PVD + 1) * S] = p

# El Torito boot record
br = bytearray(S)
br[0] = 0; br[1:6] = b'CD001'; br[6] = 1; br[7:39] = pad(b'EL TORITO SPECIFICATION', 32, b'\x00')
struct.pack_into('<I', br, 71, L_CAT)
img[L_BR * S:(L_BR + 1) * S] = br

# terminator
t = bytearray(S); t[0] = 255; t[1:6] = b'CD001'; t[6] = 1
img[L_TERM * S:(L_TERM + 1) * S] = t

# boot catalog: validation entry + default (no-emulation, 4 x 512-byte sectors)
cat = bytearray(S)
cat[0] = 1; cat[1] = 0; cat[30] = 0x55; cat[31] = 0xAA
ssum = sum(struct.unpack('<16H', bytes(cat[0:32]))) & 0xFFFF
struct.pack_into('<H', cat, 28, (-ssum) & 0xFFFF)
cat[32] = 0x88; cat[33] = 0; struct.pack_into('<H', cat, 34, 0); cat[36] = 0
struct.pack_into('<H', cat, 38, 4); struct.pack_into('<I', cat, 40, L_BOOT)
img[L_CAT * S:(L_CAT + 1) * S] = cat

img[L_BOOT * S:L_BOOT * S + len(boot_img)] = boot_img
img[L_KERN * S:L_KERN * S + len(kern)] = kern
img[L_README * S:L_README * S + len(readme)] = readme

open('BlueberryOS.iso', 'wb').write(img)
print('BOOT.BIN lba', L_BOOT, 'KERNEL lba', L_KERN, 'kernel sectors', sec(len(kern)), 'total sectors', TOTAL)
