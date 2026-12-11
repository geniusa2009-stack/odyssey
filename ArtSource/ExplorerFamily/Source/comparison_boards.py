"""Assemble the four actual, identically framed Blender renders for each view."""
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont

root=Path(__file__).resolve().parents[1]/"Comparison"
font_candidates=[Path("/System/Library/Fonts/Helvetica.ttc"),Path("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")]
font_file=next((p for p in font_candidates if p.is_file()),None)
def font(size):
    return ImageFont.truetype(str(font_file),size) if font_file else ImageFont.load_default(size=size)
shots=(("Front_Three_Quarter","Forward three-quarter"),("Side","Side elevation"),("Rear","Rear elevation"),("Pilot","Pilot eye"))
for filename,title in shots:
    w,h,pad,gap=520,435,24,10
    sheet=Image.new("RGB",(2*pad+4*w+3*gap,h+117),(23,29,33))
    d=ImageDraw.Draw(sheet)
    d.text((pad,16),"ODYSSEY  /  EXPLORER",font=font(22),fill=(238,240,239))
    d.text((sheet.width-pad,16),title,font=font(22),fill=(167,195,201),anchor="ra")
    for g in range(1,5):
        x=pad+(g-1)*(w+gap)
        with Image.open(root/f"G{g}"/(filename+".jpg")) as img:
            sheet.paste(img.resize((w,h),Image.Resampling.LANCZOS),(x,57))
        d.text((x,57+h+11),f"Generation {g}",font=font(19),fill=(230,232,231))
    sheet.save(root/(filename+".jpg"),quality=95,subsampling=0)
overview=Image.new("RGB",(1460,1310),(23,29,33))
d=ImageDraw.Draw(overview)
d.text((24,16),"ODYSSEY Explorer",font=font(30),fill=(239,240,238))
for g in range(1,5):
    x=24+(g-1)*354
    d.text((x,63),f"Generation {g}",font=font(22),fill=(179,211,215))
for row,(name,title) in enumerate(shots):
    y=104+row*299
    for g in range(1,5):
        with Image.open(root/f"G{g}"/(name+".jpg")) as im:
            overview.paste(im.resize((347,290),Image.Resampling.LANCZOS),(24+(g-1)*354,y))
overview.save(root/"Explorer_Family.jpg",quality=94,subsampling=0)
