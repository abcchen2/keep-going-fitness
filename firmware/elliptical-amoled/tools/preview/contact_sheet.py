"""Usage: contact_sheet.py OUT.png PPM_DIR name1 name2 ..."""
import sys
from PIL import Image, ImageDraw
out=sys.argv[1]; folder=sys.argv[2]; names=sys.argv[3:]
cols=3; W=466; pad=20
rows=(len(names)+cols-1)//cols
sheet=Image.new('RGB',(cols*(W+pad)+pad, rows*(W+pad+24)+pad),(30,30,34))
d=ImageDraw.Draw(sheet)
for i,n in enumerate(names):
    im=Image.open(f'{folder}/{n}.ppm'); mask=Image.new('L',(W,W),0); ImageDraw.Draw(mask).ellipse((0,0,W-1,W-1),fill=255)
    x=pad+(i%cols)*(W+pad); y=pad+(i//cols)*(W+pad+24)
    sheet.paste(im,(x,y),mask); d.text((x,y+W+4),n,fill=(200,200,200))
sheet=sheet.resize((sheet.width*2//3, sheet.height*2//3))
sheet.save(out)
