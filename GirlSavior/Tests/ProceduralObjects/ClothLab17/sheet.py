from PIL import Image,ImageDraw
import sys
w,n=map(int,sys.argv[1:3]);h=w*9//16
out=Image.new('RGB',(w*n,h*((len(sys.argv)-4+n)//n)))
for i,p in enumerate(sys.argv[3:]):
 a=Image.open(p).resize((w,h));ImageDraw.Draw(a).text((4,4),p.split('/')[-1]);out.paste(a,(i%n*w,i//n*h))
out.save('Preview.jpg',quality=93)
