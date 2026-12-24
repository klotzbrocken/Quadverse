# Kontaktbogen: bogen.py ziel.jpg spalten bild...
import sys; from PIL import Image
z,n,*b=sys.argv[1:]; n=int(n); I=[Image.open(x).convert('RGB') for x in b]; w,h=I[0].size; w,h=w//2,h//2
o=Image.new('RGB',(n*w,-(-len(I)//n)*h))
for i,x in enumerate(I): o.paste(x.resize((w,h)),(i%n*w,i//n*h))
o.save(z,quality=88)
