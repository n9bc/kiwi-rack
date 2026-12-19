# Draws the Nice Rack app icon: a rack-mount faceplate (ears, handles, a radio screen with a
# panafall) holding the Six Ears mark. Writes nicerack-icon.svg (64 px and up) and
# nicerack-icon-small.svg (16-48 px, the mark alone, bolder). Run from packaging/icon.
# The PNG, ICO and ICNS files beside the packaging scripts are rendered from these two.
import math, random
def mark(cx,cy,s,hexcol="#8A98A8",sw=1.0,rings=True):
    # Six Ears mark from site/img/icon.svg (100-unit box centred on 50,50)
    g=[f'<g transform="translate({cx-50*s:.1f} {cy-50*s:.1f}) scale({s})">']
    if rings:
        g.append('<circle cx="50" cy="50" r="15" fill="none" stroke="#4FD1C5" stroke-width="%.2f" opacity="0.5"/>'%(2.5*sw))
        g.append('<circle cx="50" cy="50" r="8" fill="none" stroke="#4FD1C5" stroke-width="%.2f" opacity="0.95"/>'%(2.5*sw))
    g.append('<circle cx="50" cy="50" r="%.1f" fill="#4FD1C5"/>'%(4*min(sw,1.4)))
    pts=[(50,26),(70.8,38),(70.8,62),(50,74),(29.2,62),(29.2,38)]
    g.append('<polygon points="%s" fill="none" stroke="%s" stroke-width="%.2f" stroke-linejoin="round"/>'%(" ".join(f"{x},{y}" for x,y in pts),hexcol,3*sw))
    for i,(x,y) in enumerate(pts):
        a=math.radians(-90+60*i); ex,ey=50+38*math.cos(a),50+38*math.sin(a); tx,ty=50+44*math.cos(a),50+44*math.sin(a)
        g.append(f'<line x1="{x}" y1="{y}" x2="{ex:.1f}" y2="{ey:.1f}" stroke="#FFB547" stroke-width="{5*sw:.2f}" stroke-linecap="round"/>')
        g.append(f'<circle cx="{tx:.1f}" cy="{ty:.1f}" r="{3.6*sw:.2f}" fill="#FFB547"/>')
    g.append('</g>'); return "\n".join(g)

defs='''<defs>
 <linearGradient id="body" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#3A4049"/><stop offset="0.5" stop-color="#22272D"/><stop offset="1" stop-color="#15181C"/></linearGradient>
 <linearGradient id="rail" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#2B3037"/><stop offset="0.5" stop-color="#4A515B"/><stop offset="1" stop-color="#262A30"/></linearGradient>
 <linearGradient id="screen" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#0A0E13"/><stop offset="0.66" stop-color="#0B1220"/><stop offset="1" stop-color="#123A9E"/></linearGradient>
 <linearGradient id="bezel" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#05070A"/><stop offset="1" stop-color="#5B636E"/></linearGradient>
 <radialGradient id="glow" cx="0.5" cy="0.4" r="0.5"><stop offset="0" stop-color="#4FD1C5" stop-opacity="0.22"/><stop offset="1" stop-color="#4FD1C5" stop-opacity="0"/></radialGradient>
 <radialGradient id="glowsmall" cx="0.5" cy="0.5" r="0.5"><stop offset="0" stop-color="#4FD1C5" stop-opacity="0.22"/><stop offset="1" stop-color="#4FD1C5" stop-opacity="0"/></radialGradient>
 <pattern id="brush" width="1024" height="6" patternUnits="userSpaceOnUse"><rect width="1024" height="3" fill="#FFFFFF" opacity="0.018"/></pattern>
 <clipPath id="tile"><rect x="100" y="100" width="824" height="824" rx="185"/></clipPath>
 <clipPath id="scr"><rect x="282" y="238" width="460" height="548" rx="22"/></clipPath>
</defs>'''
TOP=676
def waterfall():
    out=['<g clip-path="url(#scr)">']; random.seed(7)
    for y in range(TOP,790,6):
        for x in range(282,742,10):
            v=random.random()
            if v>0.55: out.append(f'<rect x="{x}" y="{y}" width="10" height="6" fill="#3B7BFF" opacity="{(v-0.55)*0.9:.2f}"/>')
    for x,w,o in [(470,6,0.9),(560,4,0.7),(372,3,0.5)]:
        out.append(f'<rect x="{x}" y="{TOP}" width="{w}" height="{790-TOP}" fill="#E6F4FF" opacity="{o}"/>')
    out.append('</g>'); return "\n".join(out)
HEAD='<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024" width="1024" height="1024">'
def big():
    s=[HEAD,'<title>Nice Rack</title>',defs,
    '<rect x="100" y="112" width="824" height="824" rx="185" fill="#000" opacity="0.35"/>',
    '<g clip-path="url(#tile)">',
    '<rect x="100" y="100" width="824" height="824" fill="url(#body)"/>',
    '<rect x="100" y="100" width="824" height="824" fill="url(#brush)"/>']
    for x in (100,800):   # rack ears: mounting slots and a D handle
        s.append(f'<rect x="{x}" y="100" width="124" height="824" fill="url(#rail)"/>')
        s.append(f'<rect x="{x+(122 if x==100 else 0)}" y="100" width="2" height="824" fill="#0A0C0F" opacity="0.8"/>')
        for y in (190,834):
            s.append(f'<rect x="{x+38}" y="{y-14}" width="48" height="28" rx="14" fill="#07090C" stroke="#5E6772" stroke-width="2"/>')
        hx=x+44
        s.append(f'<rect x="{hx}" y="330" width="36" height="364" rx="18" fill="none" stroke="#0A0C0F" stroke-width="22" opacity="0.6" transform="translate(4 6)"/>')
        s.append(f'<rect x="{hx}" y="330" width="36" height="364" rx="18" fill="none" stroke="#8C96A3" stroke-width="18"/>')
        s.append(f'<rect x="{hx}" y="330" width="36" height="364" rx="18" fill="none" stroke="#C9D1DA" stroke-width="5" opacity="0.6"/>')
    s.append('</g>')
    s.append('<rect x="101.5" y="101.5" width="821" height="821" rx="184" fill="none" stroke="#FFFFFF" stroke-opacity="0.12" stroke-width="3"/>')
    s.append('<rect x="270" y="226" width="484" height="572" rx="32" fill="url(#bezel)"/>')
    s.append('<rect x="282" y="238" width="460" height="548" rx="22" fill="url(#screen)"/>')
    s.append(waterfall())
    s.append('<rect x="282" y="238" width="460" height="548" rx="22" fill="url(#glow)"/>')
    s.append(mark(512,452,3.7))
    s.append('<path d="M304 238 H720 Q742 238 742 260 V330 Q520 290 282 360 V260 Q282 238 304 238 Z" fill="#FFFFFF" opacity="0.045"/>')
    s.append('</svg>'); return "\n".join(s)
def small():
    # 16–48 px: just the faceplate tile and a bolder mark
    return "\n".join([HEAD,'<title>Nice Rack</title>',defs,
    '<rect x="64" y="64" width="896" height="896" rx="180" fill="url(#body)"/>',
    '<rect x="64" y="64" width="896" height="896" rx="180" fill="url(#glowsmall)"/>',
    '<rect x="66" y="66" width="892" height="892" rx="178" fill="none" stroke="#FFFFFF" stroke-opacity="0.14" stroke-width="4"/>',
    mark(512,512,8.6,hexcol="#A9B6C4",sw=1.45,rings=False),
    '<circle cx="512" cy="512" r="80" fill="none" stroke="#4FD1C5" stroke-width="22"/>','</svg>'])
open("nicerack-icon.svg","w").write(big()); open("nicerack-icon-small.svg","w").write(small())
