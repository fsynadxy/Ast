import sys,xml.parsers.expat as exp,re,collections,glob
for name in glob.glob('out/*.svg'):
 ids=set();links=set();count=collections.Counter();dup=set()
 def parse(n,attrs):
  count[n]+=1
  if 'id' in attrs:
   if attrs['id'] in ids:dup.add(attrs['id'])
   ids.add(attrs['id'])
  if n=='use':links.add(attrs['xlink:href'][1:])
  for k,v in attrs.items():
   if v.startswith('url(#'):links.add(v[5:-1])
 parser=exp.ParserCreate()
 parser.StartElementHandler=parse
 with open(name,'rb') as f:parser.ParseFile(f)
 print(name,len(ids),count['animate'],count['animateTransform'],count['image'],list(dup)[:4],list(links-ids)[:4])
