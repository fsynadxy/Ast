const fs=require('fs'),{Resvg}=require('@resvg/resvg-js'),{loadImage}=require('@napi-rs/canvas')
const {asset,lib,raw,read}=require('./engine')
const range=(a,b)=>Array.from({length:b-a+1},(_,i)=>a+i)
const parts={
 locksL:[[...range(1,11),...range(31,38)],[78,60,1080,1670]],
 locksR:[[...range(12,24),...range(39,42)],[1210,286,920,1440]],
 body:[[...range(43,62),76,77,78,84,85,86,87],[535,260,1500,2520]],
 tail:[[63,64,65],[1300,1500,760,991]],
 left:[range(66,75),[65,550,1070,2060]],
 right:[range(79,83),[1265,615,570,1333]],
 head:[range(88,107),[797,0,682,716]],
 p1:[[109],[720,460,100,88]],p2:[[110],[770,533,72,84]],p3:[[111],[785,633,63,68]]
}
const fix={
 body:'M935 1105H1013V1197H993V1206H952L944 1204L945 1197H935Z',
 right:'M955 423 Q963 413 976 409 Q995 400 992 410 Q989 419 972 425 L982 439 H1038 V360 H948Z'
}
const ax=1408/2244,ay=1759/2804,local=(body)=>'<g transform="scale('+ax+' '+ay+')">'+body+'</g>'
async function prepare(vector,baking){
 let big=vector||!fs.existsSync('work/ready')
 let all='',grad,layers
 if(big){
 const [d,g]=raw('master').split('</defs>')
 grad=d.replace('<defs>','').split('</pattern>').map(item=>item+'</pattern>')
 layers=g.split('</g>').map(item=>item+'</g>')
 }
 for(const [name,[ids,box]] of Object.entries(parts)){
 let file='work/'+name+'.png'
 let [x,y,w,h]=box, region=[x*ax,y*ay,w*ax,h*ay],piece
 if(big){
 const defs=ids.map(i=>grad[i-1]).join(''),art=ids.map(i=>layers[i-1]).join('')
 if(!vector){
 let xml='<svg xmlns="http://www.w3.org/2000/svg" width="'+w+'" height="'+h+'" viewBox="'+box.join(' ')+'"><defs>'+defs+'</defs>'+art+'</svg>'
 const image=new Resvg(xml,{font:{loadSystemFonts:false}}).render()
 fs.writeFileSync(file,image.asPng())
 }else{
 all+=defs;piece=local(art)
 }}
 if(!vector)piece='<image preserveAspectRatio="none" x="'+region[0]+'" y="'+region[1]+'" width="'+region[2]+'" height="'+region[3]+'" xlink:href="data:image/png;base64,'+fs.readFileSync(file,'base64')+'"/>'
 if(fix[name])piece='<defs><clipPath id="cut'+name+'"><path clip-rule="evenodd" d="M0 0H1408V1760H0Z'+fix[name]+'"/></clipPath></defs><g clip-path="url(#cut'+name+')">'+piece+'</g>'
 asset(name,piece,region,1/ax)
 if(!baking&&!fix[name])lib[name].img=await loadImage(file)
 }
 if(!vector)fs.writeFileSync('work/ready','ok')
 for(let [k,box,res] of [['silk',[286,130,1050,1600],1.5],['silkRight',[750,340,460,948],1.6],['silkTail',[700,480,650,1140],1.5],['wing',[680,232,756,728],1.7],['locks',[0,0,1410,1230],1.45],['halo',[0,0,1200,1200],1.5]]){
 let code=fs.existsSync(k+'.svg')?raw(k):''
 if(k=='locks'){
 for(const s of ['L','R']){
 const rx=s=='L'?0:715,rw=s=='L'?715:695
 const g='<defs><clipPath id="side'+s+'"><rect x="'+rx+'" width="'+rw+'" height="1230"/></clipPath></defs><g clip-path="url(#side'+s+')">'+(s=='R'&&baking?'<use xlink:href="#locksUnder"/>':'<g id="locksUnder">'+code+'</g>')+'</g>'
 asset('base'+s,g,[rx,0,rw,1230],res)
 }
 }else asset(k,code,box,res)
 }
 for(let i=1;i<=8;i++)asset('lid'+i,local(require('./blink')(i)),[640,194,187,90],2.3)
 return all
}
module.exports=prepare
