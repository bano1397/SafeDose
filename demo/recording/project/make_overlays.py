# Renders the small scene-label pills and captions used in the edit (PNG with transparency).
from PIL import Image, ImageDraw, ImageFont
import os
OUT=os.path.join(os.path.dirname(__file__),'overlays'); os.makedirs(OUT,exist_ok=True)
B='/System/Library/Fonts/Supplemental/Arial Bold.ttf'
NAVY=(11,37,69,235); TEAL=(19,168,158,255); WHITE=(255,255,255,255)
def pill(name,num,text):
    f=ImageFont.truetype(B,30); fn=ImageFont.truetype(B,26)
    d0=ImageDraw.Draw(Image.new('RGBA',(10,10))); tw=d0.textlength(text,font=f)
    w=int(tw+120); h=64; im=Image.new('RGBA',(w,h),(0,0,0,0)); d=ImageDraw.Draw(im)
    d.rounded_rectangle((0,0,w-1,h-1),radius=32,fill=NAVY)
    d.ellipse((12,12,52,52),fill=TEAL); d.text((32,32),str(num),font=fn,fill=WHITE,anchor='mm')
    d.text((70,32),text,font=f,fill=WHITE,anchor='lm'); im.save(f'{OUT}/{name}.png')
def caption(name,text,size=34):
    f=ImageFont.truetype(B,size); d0=ImageDraw.Draw(Image.new('RGBA',(10,10))); tw=d0.textlength(text,font=f)
    w=int(tw+70); h=size+40; im=Image.new('RGBA',(w,h),(0,0,0,0)); d=ImageDraw.Draw(im)
    d.rounded_rectangle((0,0,w-1,h-1),radius=14,fill=(19,168,158,240)); d.text((w/2,h/2),text,font=f,fill=WHITE,anchor='mm'); im.save(f'{OUT}/{name}.png')
pill('s2',2,'Proof it is QNX'); pill('s3',3,'Trust is earned'); pill('s4',4,'A human decides')
pill('s5',5,'Crash the driver'); pill('s6',6,'A sensor that lies'); pill('s7',7,'The hardest failure: a frozen driver')
pill('s8',8,'Every decision is accountable'); pill('s9',9,'Evidence')
caption('cap_qnx','QNX 8.0: sensor driver · safety controller · supervisor · gateway')
caption('cap_evidence','Saved output of the fault-injection suite run on QNX (clean run 4)',30)
print(sorted(os.listdir(OUT)))
