const {execFileSync}=require('child_process')
const fs=require('fs'),crypto=require('crypto')
function one(t,s='strength'){return execFileSync('build/dance',[2244,2804,30,t,t+1,'src/'+s+'.txt'],{maxBuffer:50*1024*1024})}
let rest=one(0,'rest'),paint=fs.readFileSync('build/paintedPixels'),max=0,count=0,err=0,box=[9999,9999,0,0]
for(let i=0;i<rest.length;i+=4){
 let x=i/4%2244,y=Math.floor(i/4/2244)
 let delta=Math.max(...[0,1,2].map(c=>Math.abs(rest[i+c]-Math.min(255,paint[i+c]+255-paint[i+3]))))
 max=Math.max(max,delta);if(delta>2){count++;box=[Math.min(box[0],x),Math.min(box[1],y),Math.max(box[2],x),Math.max(box[3],y)]}
 err+=delta
}
console.log('Generated rest vs vector',max,count,err/(2244*2804),box)
let start=one(0),end=one(180)
console.log('Cycle endpoint',start.equals(end),crypto.createHash('sha256').update(start).digest('hex'))
