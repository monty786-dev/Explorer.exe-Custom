import sys
from PIL import Image, ImageDraw, ImageFont
FR='/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf'; FB='/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf'
_f={}
def font(px,b):
    k=(px,b)
    if k not in _f: _f[k]=ImageFont.truetype(FB if b else FR, max(7,int(px*0.9)))
    return _f[k]
def col(v): return (v&255,(v>>8)&255,(v>>16)&255)
def parse(fn):
    lists={}; wins=[]; cur=None; sw=sh=0
    for line in open(fn,encoding='utf-8',errors='replace').read().split('\n'):
        if line.startswith('SNAP'): _,sw,sh=line.split(); sw,sh=int(sw),int(sh)
        elif line.startswith('LIST'): cur=int(line.split()[1]); lists[cur]=[]
        elif line.startswith('ENDLIST'): cur=None
        elif line.startswith('WIN'): wins.append(tuple(map(int,line.split()[1:])))
        elif cur is not None and line: lists[cur].append(line)
    return sw,sh,lists,wins
def text(d,x,y,w,h,fl,c,px,bold,t):
    f=font(px,bold)
    if fl&0x8000:
        while t and d.textlength(t,font=f)>w: t=t[:-2]+'…' if len(t)>2 else ''
    if fl&0x10 and d.textlength(t,font=f)>w:      # DT_WORDBREAK: simple wrap
        words=t.split(); lines=[]; cur=''
        for wd in words:
            if d.textlength((cur+' '+wd).strip(),font=f)<=w: cur=(cur+' '+wd).strip()
            else: lines.append(cur); cur=wd
        lines.append(cur); lh=int(px*1.2)
        for i,ln in enumerate(lines[:2]):
            tw=d.textlength(ln,font=f); tx=x+(w-tw)/2 if fl&1 else x; d.text((tx,y+i*lh),ln,font=f,fill=col(c)); 
        return
    tw=d.textlength(t,font=f); bb=f.getbbox('Hg'); th=bb[3]-bb[1]
    tx=x+(w-tw)/2 if fl&1 else x+w-tw if fl&2 else x
    ty=y+(h-th)/2-bb[1] if fl&4 else y+h-th-bb[1] if fl&8 else y-bb[1]
    d.text((tx,ty),t,font=f,fill=col(c))
def render(lists,lid,img,ox,oy):
    d=ImageDraw.Draw(img)
    for line in lists[lid]:
        t=line[0]
        if t=='T':
            head,tx=line[2:].split('|',1); a,b,c,dd,fl,cc,px,bold=map(int,head.split()); text(d,ox+a,oy+b,c,dd,fl,cc,px,bold,tx)
        else:
            p=list(map(int,line[2:].split()))
            if t=='F': d.rectangle([ox+p[0],oy+p[1],ox+p[0]+p[2]-1,oy+p[1]+p[3]-1],fill=col(p[4]))
            elif t=='R':
                x,y,w,h,e,c1,c2=p; r=max(0,min(e//2,min(w,h)//2)); fill=None if c1==0xFFFFFFFE else col(c1); out=None if c2==0xFFFFFFFF else col(c2)
                d.rounded_rectangle([ox+x,oy+y,ox+x+w,oy+y+h],radius=r,fill=fill,outline=out)
            elif t=='E':
                x,y,w,h,c1,c2=p; fill=None if c1==0xFFFFFFFE else col(c1); out=None if c2==0xFFFFFFFF else col(c2)
                d.ellipse([ox+x,oy+y,ox+x+w,oy+y+h],fill=fill,outline=out)
            elif t=='B': render(lists,p[4],img,ox+p[0],oy+p[1])
            elif t=='I':           # placeholder for a real application icon
                x,y,w,h,ic=p; pal=[(230,120,40),(60,140,230),(90,180,90),(200,70,150),(240,200,60)]; c=pal[ic%5]
                d.rounded_rectangle([ox+x,oy+y,ox+x+w-1,oy+y+h-1],radius=max(2,w//6),fill=c); d.ellipse([ox+x+w//4,oy+y+h//4,ox+x+w*3//4,oy+y+h*3//4],fill=(255,255,255))
def snap(fn,out):
    sw,sh,lists,wins=parse(fn); cv=Image.new('RGB',(sw,sh),(0,0,0))
    for x,y,w,h,rgn,surf in wins:
        im=Image.new('RGB',(w,h),(0,0,0)); render(lists,surf,im,0,0); cv.paste(im,(x,y))
    cv.save(out); print('wrote',out)
for f in sys.argv[1:]: snap(f,f.replace('snap_','shot_').replace('.txt','.png'))
