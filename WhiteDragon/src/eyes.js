// Eye inserts, all positions in the 2244 x 2804 rest drawing.
const {Resvg}=require('@resvg/resvg-js')
const {createCanvas,ImageData}=require('@napi-rs/canvas')
const fs=require('fs')
const W=2244,H=2804,L=1032,T=320,w=262,h=120
let base=fs.readFileSync('build/paintedPixels'), patch=Buffer.alloc(w*h*4)
for(let y=0;y<h;y++)base.copy(patch,4*y*w,4*((y+T)*W+L),4*((y+T)*W+L+w))
function lid(k,R) {
 // Right is parameterized from inner canthus to temple. Preserve different eye shapes.
 let f=(o,c)=> +(o+(c-o)*k).toFixed(3)
 let a=R?'r':'l'
 const upper=R?
  `M1183 381 C1195 ${f(362,383)} 1209 ${f(358,382)} 1227 ${f(356,377)} Q1249 ${f(351,373)} 1261 ${f(361,363)} L1271 360 Q1262 364 1254 ${f(366,369)} C1227 ${f(366,383)} 1201 ${f(369,387)} 1183 381Z`:
  `M1049 409 Q1056 407 1061 ${f(402,407)} C1071 ${f(392,410)} 1086 ${f(381,410)} 1103 ${f(383,407)} C1115 ${f(382,405)} 1126 ${f(387,402)} 1131 397 Q1118 ${f(389,411)} 1102 ${f(393,413)} C1085 ${f(395,418)} 1075 ${f(403,414)} 1067 ${f(410,413)} Q1058 409 1049 409Z`
 const crease=R?`M1186 374 C1200 ${f(351,374)} 1225 ${f(353,370)} 1249 ${f(349,361)}`:`M1067 392 Q1091 ${f(363,400)} 1122 ${f(381,391)}`
 const wings=R?
  `M1230 ${f(358,379)} Q1243 ${f(354,376)} 1253 ${f(349,363)} L1248 ${f(359,373)} L1259 ${f(355,365)} Q1256 ${f(360,368)} 1250 ${f(364,375)}Z M1248 ${f(362,372)} L1267 ${f(366,370)} L1253 ${f(366,373)}Z`:
  `M1078 ${f(397,414)} Q1067 ${f(399,412)} 1056 ${f(396,401)} L1064 ${f(404,410)} L1053 ${f(405,406)} Q1066 ${f(409,414)} 1078 ${f(409,415)}Z`
 let cover=R?'M1183 381 Q1200 344 1247 347 Q1262 353 1273 361 Q1257 370 1245 384 Q1231 396 1206 389 L1183 385Z':'M1049 409 Q1062 396 1080 382 Q1109 366 1134 391 L1130 407 Q1100 427 1073 421Z'
 let mx=R?1221:1097, my=R?369:399
 const clip=R?
  `M1180 340H1276V363 L1254 ${f(365,368)} C1227 ${f(365,383)} 1201 ${f(368,387)} 1183 381Z`:
  `M1046 367H1134V397 Q1118 ${f(388,411)} 1102 ${f(392,413)} C1085 ${f(394,418)} 1075 ${f(402,414)} 1067 ${f(409,413)} L1046 409Z`
 const lower=R?'M1193 385 Q1229 390 1252 371':'M1064 409 Q1090 426 1126 408'
 let col=R?['#d39db5','#eab8ce','#f4d6e2']:['#d9a2bb','#e9b7cd','#f3d3df']
 const blinkFull=Math.min(1,Math.max(0,(k-.63)/.32))
 const glint=R?`M1225 ${f(360,376)}l4 -1`:`M1106 ${f(386,408)}l4 -1`
 return `<defs>
 <linearGradient id="skin${a}" x1="0" x2="0.18" y1="0" y2="1"><stop stop-color="${col[0]}"/><stop offset=".52" stop-color="${col[1]}"/><stop offset="1" stop-color="${col[2]}"/></linearGradient>
 <linearGradient id="ink${a}"><stop stop-color="${R?'#a96587':'#8a445f'}"/><stop offset=".42" stop-color="#692e50"/><stop offset=".72" stop-color="#622c50"/><stop offset="1" stop-color="#a76483"/></linearGradient>
 <clipPath id="open${a}"><path d="${clip}"/></clipPath></defs>
 <path d="${cover}" opacity="${blinkFull}" fill="url(#skin${a})" filter="url(#fog)"/>
 <g clip-path="url(#open${a})"><path d="${cover}" stroke="url(#skin${a})" stroke-width="4" fill="url(#skin${a})" filter="url(#fog)"/></g>
 <g filter="url(#soft)">
 <path d="${lower}" opacity="${(1-k)*.41}" fill="none" stroke="#b77293" stroke-width="1.4"/>
 <path d="${crease}" stroke="#ba738e" opacity=".65" stroke-width="1.7" fill="none"/>
 <path d="${upper}" opacity=".32" transform="translate(0 -2.5)" fill="#a76081"/>
 <path d="${wings}" fill="url(#ink${a})" opacity=".84"/>
 <path d="${upper}" fill="url(#ink${a})" opacity=".91"/>
 <path d="${glint}" stroke-width="1.1" opacity=".57" stroke="#ffbfd8"/>
 </g>`
}
function eye(k){
 return `<svg xmlns="http://www.w3.org/2000/svg" width="${w}" height="${h}" viewBox="${L} ${T} ${w} ${h}"><defs><filter id="fog" x="-70%" y="-70%" width="240%" height="240%"><feGaussianBlur stdDeviation="2.5"/></filter><filter id="soft" x="-70%" y="-70%" width="240%" height="240%"><feGaussianBlur stdDeviation="1.15"/></filter></defs>${lid(k,false)}${lid(k,true)}
 <g filter="url(#soft)"><path d="M1076 378 Q1078 401 1094 418 Q1083 403 1080 381" fill="#f8d7e2"/><path d="M1076 378 Q1079 397 1093 418" fill="none" stroke="#ffeff6" stroke-width="1.45" opacity=".95"/></g>
</svg>`
}
let files=fs.openSync('build/eyes','w')
const cs=createCanvas(w*3,h*3*5),ctx=cs.getContext('2d')
for(let i=0;i<=32;i++){
 let k=i/32, svg=eye(k)
 let fg=new Resvg(svg,{font:{loadSystemFonts:false}}).render().pixels,im=Buffer.from(patch)
 let weight=Math.min(1,k/.27);weight*=weight*(3-2*weight)
 for(let j=0;j<im.length;j+=4)for(let m=0;m<3;m++)im[j+m]=Math.min(255,Math.round((1-weight*fg[j+3]/255)*im[j+m]+fg[j+m]*weight))
 fs.writeSync(files,im)
 if(i%8===0){
 const sc=createCanvas(w,h);sc.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(im),w,h),0,0)
 ctx.drawImage(sc,0,i/8*h*3,w*3,h*3)
 }
 if(i===32)fs.writeFileSync('out/Lids.svg',svg)
}
fs.closeSync(files)
fs.writeFileSync('blink-test.png',cs.toBuffer('image/png'))
