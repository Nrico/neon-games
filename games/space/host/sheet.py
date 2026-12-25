# Contact sheet: python3 sheet.py OUT.png img1 img2 ... (4 per row)
import sys
from PIL import Image
n=sys.argv[2:]; o=Image.new('RGB',(4*388,((len(n)+3)//4)*388))
for i,f in enumerate(n): o.paste(Image.open(f).convert('RGB'),((i%4)*388,(i//4)*388))
o.save(sys.argv[1])
