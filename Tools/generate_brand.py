"""Render the ES mark and Apple icon sizes from the constrained SVG source.
Requires Pillow. No fonts or platform SVG renderer needed for these primitives.
"""
from pathlib import Path
import json
import xml.etree.ElementTree as ET
from PIL import Image, ImageDraw, ImageChops
ROOT=Path(__file__).resolve().parents[1]
SCALE=4
svg=ET.parse(ROOT/'Brand/ESPatcher.svg').getroot()
canvas=Image.new('RGBA',(1024*SCALE,1024*SCALE))
def tag(e):return e.tag.rsplit('}',1)[-1]
def ellipse(draw,e,fill=None,outline=None,width=1):
 x,y,r=(float(e.get(k,'0'))*SCALE for k in ['cx','cy','r'])
 draw.ellipse((x-r,y-r,x+r,y+r),fill=fill,outline=outline,width=width)
def render(e,parent):
 style={**parent,**e.attrib};kind=tag(e);draw=ImageDraw.Draw(canvas)
 if kind=='g':
  for child in e:render(child,style)
 elif kind=='circle':
  fill=style.get('fill','none');stroke=style.get('stroke','none')
  width=round(float(style.get('stroke-width',1))*SCALE)
  # Pillow places ellipse outlines inward; expand half the SVG stroke width.
  if stroke!='none':
   x,y,r=(float(e.get(k,'0'))*SCALE for k in ['cx','cy','r']);q=width/2
   draw.ellipse((x-r-q,y-r-q,x+r+q,y+r+q),outline=stroke,width=width)
  if fill!='none':ellipse(draw,e,fill=fill)
 elif kind=='polyline':
  points=[tuple(float(n)*SCALE for n in p.split(',')) for p in e.attrib['points'].split()]
  width=round(float(style['stroke-width'])*SCALE);draw.line(points,fill=style['stroke'],width=width)
  # Circular joins/caps implement the SVG's round stroke properties.
  for x,y in points:draw.ellipse((x-width/2,y-width/2,x+width/2,y+width/2),fill=style['stroke'])
 else:raise ValueError('Unsupported mark primitive: '+kind)
for e in svg:
 if tag(e)=='g':render(e,{})
mask=Image.new('L',canvas.size,255);draw=ImageDraw.Draw(mask)
for e in svg.findall('.//{*}mask/{*}g/{*}circle'):ellipse(draw,e,fill=0)
canvas.putalpha(ImageChops.multiply(canvas.getchannel('A'),mask))
background=Image.new('RGB',canvas.size,(17,22,27));background.paste(canvas,mask=canvas.getchannel('A'))
background.resize((1024,1024),Image.Resampling.LANCZOS).save(ROOT/'Brand/ESPatcher.png')
icons=ROOT/'Apple/Assets.xcassets/AppIcon.appiconset'
for entry in json.loads((icons/'Contents.json').read_text())['images']:
 if 'filename' not in entry:continue
 size=round(float(entry['size'].split('x')[0])*float(entry.get('scale','1x').rstrip('x')))
 background.resize((size,size),Image.Resampling.LANCZOS).save(icons/entry['filename'])
print('Updated ES mark and all Apple app icon sizes from Brand/ESPatcher.svg')
