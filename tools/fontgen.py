# Regenerates font.c (Inter, run on a machine that has Inter + Pillow). The kernel scales these glyphs at run time to any screen size.
# font0: Inter SemiBold  (title, pill, date, status clock)   source size 64 px
# font1: Inter Bold      (lock clock, battery digits, large titles)         source size 112 px, digits made tabular like font-variant-numeric:tabular-nums
import os
from PIL import Image, ImageDraw, ImageFont
D='/usr/share/fonts/opentype/inter/'
def F(n,s):
    p=D+n
    if not os.path.exists(p): p='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
    return ImageFont.truetype(p,s)
letters=''.join(chr(c) for c in list(range(65,91))+list(range(97,123)))
punct=''.join(chr(c) for c in range(33,127) if not chr(c).isalnum())   # all printable ASCII, so apps can show any text
specs=[('Inter-SemiBold.otf',64,letters+punct+'0123456789 ',False),('Inter-Bold.otf',112,letters+punct+'0123456789 ',True)]
data=bytearray(); out=[]
for i,(fn,sz,chars,tab_digits) in enumerate(specs):
    f=F(fn,sz); tab={}
    dadv=max(int(round(f.getlength(c)*64)) for c in '0123456789') if tab_digits else 0
    for ch in sorted(set(chars)):
        adv=int(round(f.getlength(ch)*64))
        l,t,r,b=f.getbbox(ch,anchor='ls'); w,h=r-l,b-t
        shift=0
        if tab_digits and ch.isdigit(): shift=(dadv-adv)//128; adv=dadv      # centre the glyph in the shared digit cell
        if ch==' ' or w<=0 or h<=0: tab[ord(ch)]=(0,0,0,0,0,adv); continue
        im=Image.new('L',(w,h),0); ImageDraw.Draw(im).text((-l,-t),ch,font=f,fill=255,anchor='ls')
        off=len(data); data+=im.tobytes(); tab[ord(ch)]=(off,w,h,l+shift,t,adv)
    ents=[]
    for c in range(128):
        o,w,h,xo,yo,adv=tab.get(c,(0,0,0,0,0,0)); ents.append('{%d,%d,%d,%d,%d,%d}'%(o,w,h,xo,yo,adv))
    out.append('const Glyph font%d[128]={%s};'%(i,','.join(ents)))
s='typedef struct{unsigned int off;unsigned char w,h;short xo,yo;unsigned short adv;}Glyph;\n'
s+='\n'.join(out)+'\nconst Glyph* const FONTS[2]={font0,font1};\n'
s+='const unsigned char fontdata[]={'+','.join(map(str,data))+'};\n'
open('font.c','w').write(s); print('font data bytes',len(data))
