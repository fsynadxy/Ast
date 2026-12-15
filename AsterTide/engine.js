const fs=require('fs'),{Resvg}=require('@resvg/resvg-js'),{createCanvas,loadImage}=require('@napi-rs/canvas')
const fmt=x=>Number(x.toFixed(5)),fmt2=x=>Number(x.toFixed(2))
const read=f=>fs.readFileSync(f,'utf8'),raw=f=>read(f+'.svg').replace(/^[\s\S]*?<svg[^>]*>/,'').replace(/<\/svg>\s*$/,'')
const lib={},graph=[],stack=[],useVector=process.argv[2]=='vector'
let tree=graph,index=0,first=true
function asset(key,xml,box,res=1){lib[key]={xml,box,res}}
function put(id,x=0,y=0,r=0,s=1,a=1,ox=0,oy=0,sy=s,run){
 let n
 if(first) {n={id,ox,oy,children:[],seq:[]};tree.push(n)}
 else n=tree[index]
 if(!n||n.id!==id)throw Error(id)
 n.seq.push([x,y,r,s,sy,Math.max(0,Math.min(1,a)),-ox,-oy])
 index++
 if(run){let keep=[tree,index];tree=n.children;index=0;run();[tree,index]=keep}
}
function group(x,y,r,s,a,ox,oy,run,sy=s){put('',x,y,r,s,a,ox,oy,sy,run)}
function record(fn,t){index=0;fn(t);first=false}
function split(samples,i,j,limit,out){
 let k=0,big=limit
 for(let q=i+1;q<j;q++)for(let l=0;l<samples[q].length;l++){
   let d=Math.abs(samples[q][l]-samples[i][l]-(samples[j][l]-samples[i][l])*(q-i)/(j-i))
   if(d>big){big=d;k=q}
 }
 if(k){split(samples,i,k,limit,out);out.push(k);split(samples,k,j,limit,out)}
}
function tag(samples,t,err,inner){
 const opacity=t=='opacity', trim=t=='scale'?fmt:fmt2
 const start=samples[0],val=row=>row.map(trim).join(' ')
 if(samples.every(v=>v.every((c,i)=>Math.abs(c-start[i])<err))){
  if(val(start)==({rotate:'0',translate:'0 0',scale:'1 1',opacity:'1'})[t])return inner
  return '<g '+(opacity?'opacity="'+val(start):'transform="'+t+'('+val(start)+')')+'">'+inner+'</g>'
 }
 let end=samples.length-1,ix=[0];split(samples,0,end,err,ix);ix.push(end)
 let a=opacity?'animate attributeName="opacity"':'animateTransform attributeName="transform" type="'+t+'"'
 return '<g><'+a+' dur="27s" fill="freeze" keyTimes="'+ix.map(i=>fmt(i/end)).join(';')+'" values="'+ix.map(i=>val(samples[i])).join(';')+'"/>'+inner+'</g>'
}
function bake(tree){
 return tree.map(({id,ox,oy,seq,children})=>{
 let inner=id?'<use xlink:href="#art-'+id+'"/>':bake(children)
 inner=tag(seq.map(v=>v.slice(6,8)),'translate',.08,inner)
 inner=tag(seq.map(v=>v.slice(3,5)),'scale',.00025,inner)
 inner=tag(seq.map(v=>[v[2]]),'rotate',.022,inner)
 inner=tag(seq.map(v=>v.slice(0,2)),'translate',.12,inner)
 inner=tag(seq.map(v=>[v[5]]),'opacity',.008,inner)
 return inner
 }).join('')
}
function wrap(xml,box=[0,0,1080,1440],res=1){
 return '<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="'+Math.round(box[2]*res)+'" height="'+Math.round(box[3]*res)+'" viewBox="'+box.join(' ')+'" preserveAspectRatio="none">'+xml+'</svg>'
}
async function make(fn,define){
 let mode=process.argv[2],xml=mode=='vector'||mode=='lite'
 let defs=await define(useVector,xml)
 if(xml){
 for(let i=0;i<=810;i++)record(fn,i/30)
 let art=Object.entries(lib).map(([k,v])=>'<g id="art-'+k+'">'+v.xml+'</g>').join('\n')
 const movie=wrap('<title>星潮 · Aster Tide</title><desc>27 s · 150 BPM · White Dragon</desc><defs>'+defs+art+'</defs>'+bake(graph)).replace('preserveAspectRatio="none"','preserveAspectRatio="xMidYMid meet" style="display:block;max-width:100vw;max-height:100vh;margin:auto;background:#0c0815"')
 fs.writeFileSync('out/'+(useVector?'AsterTide':'AsterTide-lite')+'.svg',movie)
 return
 }
 for(let [k,o] of Object.entries(lib)){
 if(!o.img){
 let bitmap=new Resvg(wrap(o.xml,o.box,o.res),{font:{loadSystemFonts:false}}).render()
 o.img=await loadImage(bitmap.asPng())
 }
 }
 const w=+process.argv[3],h=Math.round(w*4/3); let can,ctx
 function draw(nodes){
 for(let n of nodes){
 let [x,y,r,s,b,a]=n.seq[0]
 if(a<=0.001||s*b==0)continue
 ctx.save();ctx.translate(x,y);if(r)ctx.rotate(r*Math.PI/180)
 ctx.scale(s,b);ctx.translate(-n.ox,-n.oy);if(a<1)ctx.globalAlpha*=a
 if(n.id){let o=lib[n.id];ctx.drawImage(o.img,...o.box)}
 else draw(n.children)
 ctx.restore()
 }}
 let counter=1;function frame(t){
 if(!can||counter++%24==0){can=createCanvas(w,h);ctx=can.getContext('2d')}
 graph.length=0;first=true;record(fn,t)
 ctx.save();ctx.scale(w/1080,h/1440)
 ctx.imageSmoothingQuality='low';draw(graph);ctx.restore()
 }
 if(mode=='check'){for(const t of process.argv.slice(4)){frame(+t);fs.writeFileSync('work/f'+t+'.png',can.toBuffer('image/png'))}}
 else for(let i=+process.argv[4];i<+process.argv[5];i++){
 frame(i/30)
 if(i%60===0)console.error('frame',i,Date.now(),process.memoryUsage().rss/1e6)
 if(!process.stdout.write(can.data()))await new Promise(r=>process.stdout.once('drain',r))
 }
}
module.exports={asset,put,group,lib,raw,make,read,fmt2}
