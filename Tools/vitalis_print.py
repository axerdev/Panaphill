"""Parametric silkscreen for the Vitalis metalwork. Coordinates follow the artist's 1600px layout."""
import cairo as cr, math, sys, re
from math import *
from pathlib import Path
out=Path(sys.argv[1])
out.mkdir(exist_ok=True, parents=True)
ink='#060508'; white='#fffdf8'
def colour(h):
    return tuple(int(h[i:i+2],16)/255 for i in [1,3,5])
def col(h):
    g.set_source_rgb(*colour(h))
def shape(h,stroke=None,w=1):
    if stroke:
        col(stroke);g.set_line_width(w);g.stroke_preserve()
    if h:
        col(h);g.fill()
    else:g.new_path()
def rr(x,y,w,h,r):
    g.new_sub_path()
    for i,(a,b) in enumerate([(x+w-r,y+r),(x+w-r,y+h-r),(x+r,y+h-r),(x+r,y+r)]):
        g.arc(a,b,r,pi/2*(i-1),pi/2*i)
    g.close_path()
def disk(x,y,r,fill,line=ink,w=14):
    g.new_sub_path();g.arc(x,y,r,0,2*pi);g.close_path();shape(fill,line,w)
def path(s,x=0,y=0,sx=1,sy=1):
    parts=iter(re.findall('[A-Z]|-?[0-9.]+',s))
    for op in parts:
        n={'M':1,'L':1,'C':3,'Z':0}[op]
        p=[]
        for i in range(n):
            p.extend([x+float(next(parts))*sx,y+float(next(parts))*sy])
        {'M':g.move_to,'L':g.line_to,'C':g.curve_to,'Z':g.close_path}[op](*p)
def label(s,x,y,w,h,gap=1.4,bold=True,angle=0,paint=white,edge=0,font='Arial'):
    g.save()
    g.translate(x,y);g.rotate(angle)
    g.select_font_face(font,0,1 if bold else 0)
    g.set_font_size(100)
    cur=0
    for ch in s:
        g.move_to(cur,0)
        g.text_path(ch)
        cur+=g.text_extents(ch).x_advance+100*gap/h
    a,b,c,d=g.path_extents()
    original=list(g.copy_path())
    g.new_path();g.scale(w/(c-a),h/(d-b));g.translate(-(a+c)/2,-(b+d)/2)
    for k,pts in original:
        (g.move_to,g.line_to,g.curve_to,g.close_path)[k](*pts)
    g.restore()
    shape(paint,ink if edge else None,edge)
def window():
    # The border is a continuous black rail around the rose window.
    g.save();rr(204,298,1192,984,55);col(ink);g.fill_preserve();g.clip()
    g.new_path();rr(217,310,1166,960,49);g.clip()
    g.save();g.translate(801,790)
    palette=['#d21423','#940912','#ec2028','#b30c1c','#720712','#d7141c','#ee3030','#800713']
    def spoke(angle,a,b):
        g.move_to(a*cos(angle),a*sin(angle));g.line_to(b*cos(angle),b*sin(angle))
    def ring(a,b,n,offset,colors,lw):
        for j in range(n):
            t=2*pi*(j+offset)/n;u=t+2*pi/n
            g.new_path();g.arc(0,0,b,t,u);g.arc_negative(0,0,a,u,t);g.close_path()
            shape(colors[j%len(colors)],ink,lw)
    ring(210,808,60,-.5,['#c90e18','#790710','#e01b28','#a10818','#ec2028','#890714'],13)
    # Radial gothic tracery, with secondary panes in each lancet
    for j in range(16):
        g.save();g.rotate(j*pi/8)
        g.save();g.scale(1,1.04 if j%2 else 1)
        path('M -58 -224 C -74 -297 -78 -383 0 -433 C 78 -383 74 -297 58 -224 Z')
        shape(['#df1422','#8a0810','#ea2534','#b60b1b'][j%4],ink,15)
        path('M 0 -428 L 0 -222 M -67 -335 L 67 -335');shape(None,ink,13)
        g.restore();g.restore()
    ring(201,238,32,-.5,['#91060c','#f2242b','#bf0b1c','#66060c'],12)
    ring(111,206,16,-.5,['#de1021','#a70817','#ee2827','#880814'],12)
    disk(0,0,114,'#a70c17',ink,13)
    for j in range(12):
        t=j*pi/6
        disk(96*cos(t),96*sin(t),18,'#ee342f' if j%2==0 else '#730813',ink,9)
    for j in range(8):
        t=(j+.5)*pi/4
        disk(67*cos(t),67*sin(t),27,'#ed1b29',ink,10)
    disk(0,0,44,'#770716');disk(0,0,20,'#df1520',ink,10)
    # Corner leaves and round medallions
    for a in [-1,1]:
        for b in [-1,1]:
            g.save();g.scale(a,b)
            for x,y,angle,h in [(491,387,.24,137),(410,428,1.02,120),(366,346,.54,148)]:
                g.save();g.translate(x,y);g.rotate(angle)
                g.move_to(-h,0);g.curve_to(-58,-85,74,-72,h,0);g.curve_to(56,83,-51,69,-h,0);g.close_path()
                shape('#b30b18' if angle!=.24 else '#e8212b',ink,16)
                path('M -153 0 L 150 0');shape(None,ink,13);g.restore()
            for x,y,r,c in [(366,444,47,'#d91320'),(452,367,43,'#840711'),(505,271,47,'#e7242a'),(553,170,44,'#a40812'),(578,53,49,'#ed2028'),(270,508,44,'#ef2229')]:
                disk(x,y,r,c)
            g.restore()
    g.restore();g.restore()
    # Control and jack legends
    for s,x,w in [('BLEND',312,91),('REVERB',507,107),('DAMPING/',706,153),('FEEDBACK',899,151),('PRE-DELAY',1100,150),('MODE',1291,86)]:
        label(s,x,601,w,20,1.7,edge=2.7)
    for s,x in [('TIME',508),('TONE',705)]:
        label(s,x,631,71,20,2,edge=2.7)
    for y,t,w in [(332,'PUSH',65),(356,'PRESET',85)]:
        label(t,1289,y,w,16,1.5,edge=2)
    for x,s in [(237,'OUTPUTS'),(1367,'INPUTS')]:
        for y,n,w in [(789,'R',14),(882,s,118 if x<800 else 95),(970,'L',12),(1002,'/',11),(1056,'MONO',80)]:
            label(n,x,y,w,18,1.6,n not in ['MONO','/'],-pi/2,edge=1)
    label('9V',778,336,31,16,1.4,edge=2)
    g.arc(813,335,16,radians(28),radians(332));shape(None,white,4)
    disk(813,335,9,white,None)
    label('−',813,335,10,2.4,0,paint=ink)
    label('+',838,335,12,12,0)
    # Mode ladder with white border and recessed jewel sockets
    rr(965,638,285,386,23);shape(white,ink,20)
    g.save();rr(969,642,277,378,20);g.clip()
    for j,s in enumerate(['GRAIL SPRING','ACCU SPRING','HALL','ROOM','PLATE','REVERSE','GRAIL FLERB','ECHO','PRESET']):
        cy=662+42.35*j
        g.rectangle(966,cy-21.6,286,43)
        shape(white if j==8 else ('#cb101d' if j%2 else '#4c060e'))
        w=[161,155,62,70,73,109,142,66,92][j]
        label(s,1032+w/2,cy,w,16,1.5,paint='#ae0b16' if j==8 else white)
        disk(997,cy,14,ink,None)
    g.restore()
    label('BEAT',560,1117,60,17,1.3,edge=3)
    label('STATUS',1062,1116,91,17,1.3,edge=3)
    label('TAP  /  INFINITE',414,1237,191,19,1.25,edge=3)
    label('BYPASS',1196,1236,97,19,1.5,edge=3)
    label('MADE IN NYC, USA',800,1242,274,20,2.7,edge=3)
# Tall, narrow contrast lettering. All coordinates in a 250-unit cap height.
letters={
'V':(122,'M 0 0 L 50 0 L 50 8 L 37 8 L 73 210 L 102 8 L 88 8 L 88 0 L 122 0 L 122 8 L 113 8 L 75 250 L 55 250 L 10 8 L 0 8 Z'),
'i':(43,'M 0 82 L 32 82 L 32 241 L 43 241 L 43 249 L 1 249 L 1 241 L 11 241 L 11 90 L 0 90 Z M 8 44 C 8 20 33 20 33 44 C 33 67 8 67 8 44 Z'),
't':(57,'M 1 82 L 12 82 L 22 51 L 31 51 L 31 82 L 55 82 L 55 91 L 31 91 L 31 210 C 31 235 36 241 56 241 L 56 250 C 18 250 10 235 10 207 L 10 91 L 1 91 Z'),
'a':(79,'M 15 85 C 48 73 70 87 70 115 L 70 241 L 79 241 L 79 249 L 52 249 L 50 241 C 30 265 2 243 2 197 C 2 160 19 131 49 117 C 49 101 43 89 28 90 L 25 106 L 15 106 Z M 49 127 C 28 143 23 169 23 199 C 23 229 30 242 39 242 C 45 242 49 236 49 228 Z'),
'l':(44,'M 1 0 L 33 0 L 33 241 L 44 241 L 44 249 L 1 249 L 1 241 L 12 241 L 12 8 L 1 8 Z'),
's':(73,'M 65 87 L 65 111 L 55 111 L 52 91 C 31 83 19 97 19 114 C 19 142 73 160 73 204 C 73 244 47 261 6 245 L 6 216 L 16 216 L 20 239 C 41 249 57 237 57 216 C 57 181 2 167 2 120 C 2 87 26 70 65 87 Z')}
def title():
    x=279
    scale=644/(sum(letters[ch][0] for ch in 'Vitalis')+6*9)
    for ch in 'Vitalis':
        w,d=letters[ch];path(d,x,695,scale,1);x+=(w+9)*scale
def sub():
    # Extended geometric caps
    chars={'S':'M 35 6 C 35 2 33 0 28 0 L 7 0 C 2 0 0 2 0 6 L 0 9 C 0 13 3 15 8 15 L 28 15 C 34 15 35 17 35 21 L 35 24 C 35 28 32 30 27 30 L 7 30 C 2 30 0 28 0 24',
           'T':'M 0 0 L 35 0 M 17.5 0 L 17.5 30',
           'E':'M 33 0 L 0 0 L 0 30 L 33 30 M 0 15 L 30 15',
           'R':'M 0 30 L 0 0 L 26 0 C 33 0 35 2 35 8 C 35 14 33 16 26 16 L 0 16 M 23 16 L 35 30',
           'O':'M 10 0 L 25 0 C 33 0 35 3 35 10 L 35 20 C 35 27 33 30 25 30 L 10 30 C 2 30 0 27 0 20 L 0 10 C 0 3 2 0 10 0 Z',
           'V':'M 0 0 L 16 30 L 20 30 L 36 0',
           'B':'M 0 15 L 25 15 C 32 15 33 12 33 7 C 33 2 31 0 24 0 L 0 0 L 0 30 L 26 30 C 33 30 35 28 35 23 C 35 18 34 15 25 15'}
    x=306
    for ch in 'STEREO REVERB':
        if ch==' ':x+=27;continue
        path(chars[ch],x,975,1.01,1.04);x+=50.4
    g.set_line_cap(cr.LINE_CAP_SQUARE);g.set_line_width(20);col(ink);g.stroke_preserve()
    g.set_line_width(5.8);col(white);g.stroke();g.set_line_cap(cr.LINE_CAP_BUTT)
def brand():
    # fine calligraphic, split pointed serifs
    shapes={
    'b':(48,'M 0 8 L 16 0 L 16 25 C 33 12 48 24 48 43 C 48 64 32 77 7 70 L 7 11 L 0 11 Z M 16 29 L 16 66 C 36 76 41 59 39 43 C 37 28 28 21 16 29 Z'),
    'e':(43,'M 42 65 C 18 84 1 64 1 46 C 1 22 25 12 41 29 L 12 54 C 17 68 28 72 41 62 Z M 11 51 L 32 31 C 20 13 4 31 11 51 Z'),
    'x':(48,'M 0 23 L 20 23 L 20 25 L 15 26 L 26 42 L 38 25 L 33 25 L 33 23 L 46 23 L 46 25 L 42 26 L 28 45 L 43 68 L 48 70 L 48 72 L 27 72 L 27 70 L 33 68 L 21 51 L 8 68 L 15 70 L 15 72 L 0 72 L 0 70 L 4 68 L 19 48 L 5 26 L 0 25 Z'),
    'w':(68,'M 0 22 L 20 22 L 20 25 L 15 25 L 26 59 L 36 22 L 39 22 L 51 59 L 61 25 L 55 25 L 55 22 L 68 22 L 68 25 L 65 25 L 51 72 L 46 72 L 34 36 L 24 72 L 19 72 L 4 25 L 0 25 Z'),
    'o':(47,'M 0 47 C 0 13 47 11 47 47 C 47 82 0 83 0 47 Z M 10 46 C 10 77 37 80 37 48 C 37 16 10 13 10 46 Z'),
    'r':(35,'M 0 29 L 14 21 L 14 32 C 19 23 26 18 35 23 L 31 32 C 26 27 21 27 15 37 L 15 68 L 24 70 L 24 72 L 0 72 L 0 70 L 6 68 L 6 30 Z'),
    'k':(49,'M 0 8 L 16 0 L 16 47 L 38 25 L 29 24 L 29 22 L 45 22 L 45 24 L 41 26 L 24 43 L 45 68 L 49 70 L 49 72 L 27 72 L 27 70 L 33 68 L 16 48 L 16 68 L 22 70 L 22 72 L 0 72 L 0 70 L 7 68 L 7 11 L 0 11 Z'),
    's':(34,'M 31 24 L 31 35 L 28 35 C 27 22 9 20 9 31 C 9 42 34 44 34 59 C 34 72 17 77 2 70 L 1 58 L 4 58 C 7 73 26 75 26 63 C 26 51 1 50 1 34 C 1 23 16 18 31 24 Z')}
    x=599
    for ch in 'bexworks':
        w,d=shapes[ch];path(d,x,1145,1.055,.94);x+=(w+2)*1.055
def face(dst,k,include=True):
    global g
    g=cr.Context(dst);g.scale(k,k);g.translate(-192,-288)
    g.set_line_join(cr.LINE_JOIN_ROUND);g.set_fill_rule(cr.FILL_RULE_EVEN_ODD)
    opt=cr.FontOptions();opt.set_hint_metrics(cr.HINT_METRICS_OFF);opt.set_hint_style(cr.HINT_STYLE_NONE);g.set_font_options(opt)
    window();sub()
    for name,fn,stroke in [('Vitalis',title,22),('bexworks',brand,5)]:
        g.new_path();fn()
        col(ink);g.set_line_width(stroke);g.stroke_preserve()
        shape(white if include else ink)
    if isinstance(dst,cr.ImageSurface): dst.write_to_png(str(out/('layout.png' if include else 'plate.png')))
    dst.finish()
face(cr.ImageSurface(cr.FORMAT_ARGB32,4864,4032),4,False)
