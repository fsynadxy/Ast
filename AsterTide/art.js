const {asset,fmt2:q}=require('./engine')
const screen=[0,0,1080,1440]
let seed=17839
const R=()=>((seed=seed*16807%2147483647)/2147483647)
const stars='M0 -25 Q1 -3 4 -2 L15 0 L4 2 Q1 3 0 25 Q-1 3 -4 2 L-15 0 L-4 -2 Q-1 -3 0 -25'
const seq=(n,f)=>Array.from({length:n},(_,i)=>f(i)).join('')
const stops=(list)=>list.map(([o,c,a=1])=>'<stop offset="'+o+'" stop-color="#'+c+'" stop-opacity="'+a+'"/>').join('')
const radial=(id,list)=>'<radialGradient id="'+id+'">'+stops(list)+'</radialGradient>'
const down=(id,list)=>'<linearGradient id="'+id+'" x2="0%" y2="100%">'+stops(list)+'</linearGradient>'
const dot=(x,y,r,c,a)=>'<circle cx="'+q(x)+'" cy="'+q(y)+'" r="'+q(r)+'" fill="'+c+'" opacity="'+q(a)+'"/>'
const glow=(id,x,y,rx,ry)=>'<ellipse cx="'+x+'" cy="'+y+'" rx="'+rx+'" ry="'+ry+'" fill="url(#'+id+')"/>'
const transform=(x,y,a,s,inner)=>'<g transform="translate('+q(x)+' '+q(y)+') rotate('+q(a)+') scale('+q(s)+')">'+inner+'</g>'
function art(){
 asset('streak','<linearGradient id="streak"><stop stop-color="#ffefbf"/><stop offset=".33" stop-color="#ffca9b" stop-opacity=".6"/><stop offset="1" stop-color="#ffc0d4" stop-opacity="0"/></linearGradient><path fill="url(#streak)" d="M0 -2L720 0L0 2Z"/>',[-1,-5,726,10],1)
 const sky=down('sky',[[0,'0b0b25'],[.29,'25204b'],[.58,'58345f'],[.77,'a75377'],[.88,'f69995'],[.92,'884465'],[1,'211636']])
 +radial('violet',[[0,'887ff5',.61],[.4,'645ce5',.36],[1,'5d58ef',0]])+radial('rose',[[0,'ffe1be',.85],[.16,'ffafaa',.74],[.62,'ed367f',.39],[1,'7018b3',0]])
 +radial('plume',[[0,'dfa2ff',.15],[1,'bc8dff',0]])
 +'<rect width="1080" height="1440" fill="url(#sky)"/>'+glow('violet',238,470,621,577)+glow('rose',870,767,760,829)
 +seq(170,i=>{let x=R()*1380-200,y=800-x*.57+(R()+R()-1)*350,w=R()*150+33;return transform(x,y,-22,1,glow('plume',0,0,q(w*1.35),q(w*.48)))})
 +seq(880,i=>{let x=R()*1080,y=1190*R(),r=R()**5*1.4+.4;return dot(x,y,r,i%2?'#ffdcb7':'#c8e4ff',R()**2*.88+.1)})
 asset('sky',sky,screen,1.25)
 let spires=down('steeple',[[0,'452e5b'],[.78,'372148'],[1,'382247']])+down('mist',[[0,'ffceed',0],[.7,'f9a9b5',.37],[1,'f7b69a',.77]])
 let city=''
 for(let i=0;i<95;i++){
 const x=R()*1600-250,y=1231-22*R(),s=.085+R()**2*(.2+.52*Math.abs(x-540)/540)
 city+=transform(x,y,0,s,'<path d="M-40 340V-26L-57 -34L-30 -39V-118L-40 -124L-22 -128Q-6 -193 0 -308Q6 -193 22 -128L40 -124L30 -118V-39L57 -34L40 -26V340Z" fill="url(#steeple)"/><path d="M-13 -52V-92Q-13 -108 0 -118Q13 -108 13 -92V-52Z" fill="#ffc4a8"/><path d="M0 -121V-50" stroke="#48315f" stroke-width="6"/>')
 }
 asset('city',spires+city+'<rect x="-250" y="940" width="1600" height="320" fill="url(#mist)"/>',[-250,890,1600,355])
 const sea=down('deep',[[0,'ffddcd'],[.04,'cc7c90'],[.17,'9a5579'],[.43,'603561'],[1,'130f32']])+radial('tide',[[0,'fffdd8',.7],[.44,'ffd78d',.29],[1,'ffd490',0]])
 +'<rect y="1232" width="1080" height="208" fill="url(#deep)"/>'+glow('tide',516,1226,510,210)
 +seq(670,()=>{let k=R()**1.7,x=R()*1080,y=1232+208*k;return '<path d="M'+q(x)+' '+q(y)+'l'+q(3+R()*(32+140*k))+' 0" stroke="'+(R()<.55?'#ffecd4':'#321645')+'" stroke-width="'+q(.2+R()*(.65+k*2))+'" opacity="'+q(.1+R()*.32)+'"/>'})
 asset('sea',sea,[0,1232,1080,208])
 asset('rip','<g fill="none" stroke="#ffedd0"><ellipse rx="421" ry="55" stroke-width="2"/><ellipse rx="433" ry="60" opacity=".48"/><path d="M-476 0Q-442 80 0 74Q442 80 476 0" opacity=".32" stroke-width="2"/></g>',[-480,-80,960,160])
 asset('dawn',radial('day',[[0,'fffaca'],[.33,'ffb184',.7],[.7,'ee4c6e',.42],[1,'94206d',0]])+glow('day',0,0,900,900),[-900,-900,1800,1800],.7)
 asset('dusk',down('night',[[0,'07041c'],[.57,'100829'],[1,'391248']])+'<rect width="1080" height="1440" fill="url(#night)"/>',screen,.45)
 asset('edge',radial('rim',[[0,'1f0e41',0],[.67,'230c32',0],[1,'0b0627',.56]])+glow('rim',540,691,822,1020),screen)
 asset('glow',radial('gl',[[0,'fffdec'],[.07,'ffe3b6',.96],[.17,'ffc57c',.68],[.41,'ff7972',.3],[1,'f74371',0]])+glow('gl',0,0,120,120),[-120,-120,240,240])
 asset('spark',radial('sp',[[0,'ffffff'],[.08,'fff2dc',.9],[.24,'ffc076',.33],[1,'ffa769',0]])+glow('sp',0,0,34,34)+'<path fill="#fff4c9" d="'+stars+'"/><path fill="#fff" transform="rotate(45) scale(.43 .3)" d="'+stars+'"/>',[-35,-35,70,70],2.2)
 asset('flash','<rect width="1080" height="1440" fill="#fff5e6"/>',screen,.25)
 asset('moon',radial('luna',[[0,'ffcaa3',.01],[.65,'ffbda2',.15],[.91,'ffd7bd',.26],[.98,'fff1c1',.53],[1,'fffbdd',.94]])+dot(0,0,443,'url(#luna)',1)+'<path fill="#ffe6ca" opacity=".5" d="M-363 -254A443 443 0 1 0 435 84A422 422 0 1 1 -363 -254Z"/><circle r="460" fill="none" stroke="#fbcbaf" stroke-width="1.5"/>',[-463,-463,926,926],1.4)
 for(let l=0;l<3;l++){
 let dust=radial('blur'+l,[[0,'fff6d0',.96],[.25,'ffc992',.64],[1,'ff7893',0]])+seq(164,i=>{
 let x=R()*1600-800,y=R()*2000-1000,r=R()**3
 return dot(x,y,1+r*2.0,'#fff5cc',.12+.67*R())+(r>.44?dot(x,y,16*r,'url(#blur'+l+')',.58):'')
 })
 asset('dust'+l,dust,[-820,-1020,1640,2040],.68)
 }
 let wind=radial('wave',[[0,'ffc284',0],[.55,'ffc798',.16],[.91,'ffe1ac',.82],[1,'fffedb',.12]])
 +seq(4,i=>'<ellipse fill="none" stroke="url(#wave)" stroke-width="'+[2.1,1.4,.8,1][i]+'" rx="'+(800-i*5)+'" ry="'+(350-5*i)+'" transform="rotate('+[0,.38,-.7,-2.2][i]+')"/>')
 +seq(240,i=>{let a=R()*Math.PI*2,r=R()**3*50;return dot((798+r)*Math.cos(a),(349+r)*Math.sin(a),.5+R()**3*2.2,'#ffe7b7',R()*.9)})
 asset('wind',wind,[-860,-410,1720,820],1)
 asset('shock','<g fill="none" stroke="#ffdfaf"><circle r="322" stroke-width="1.6"/><circle r="330" opacity=".85" stroke-dasharray="2 9"/><circle r="345" opacity=".5"/></g>',[-352,-352,704,704],1.45)
 const butter=down('gossamer',[[0,'fffee3'],[.31,'fff4b0'],[.55,'ffb788'],[1,'e73568']])
 +'<g stroke="#fff3b4" stroke-width="1.35" stroke-linejoin="round"><path fill="url(#gossamer)" d="M0 1 Q6 -45 55 -61 Q53 -12 30 -7 Q57 4 30 15 Q28 28 21 25 Q14 39 15 47 Q10 41 12 30 Q-1 23 0 1Z"/><path fill="none" d="M0 0 Q14 -26 55 -61 M0 0 Q25 -22 39 -22 M0 0 Q20 -6 30 -7 M1 1 Q15 -3 30 15 M0 0L21 25 M3 -9Q0 -21 12 -29"/></g>'+dot(25,-22,3,'#ffeba8',1)+dot(13,12,5,'#fffbdd',.8)
 asset('butter',butter,[-6,-70,68,124],2)
 const leaf=down('petal',[[0,'fff8ee'],[.26,'ffcfde'],[.73,'f374a1'],[1,'b71856']])
 +'<path d="M-26 -10 Q-13 -23 5 -9 Q12 -8 23 10 C10 10 0 24 -20 8 Q-27 3 -26 -10" fill="url(#petal)" stroke="#ffc6c6" stroke-width=".85"/><path d="M-26 -10Q-12 -13 -4 -3Q5 6 23 10Q9 13 -9 2Z" fill="#ffeded" opacity=".62"/>'
 asset('rose',leaf,[-30,-20,60,40],2)
}
module.exports=art
