const fs=require('fs'), {Resvg}=require('@resvg/resvg-js')
let s=fs.readFileSync('out/WhiteDragon.svg','utf8')
const render=(svg,filename)=>{
 let resvg=new Resvg(svg,{font:{loadSystemFonts:false}}),r=resvg.render()
 fs.writeFileSync('build/'+filename+'.png',r.asPng())
 fs.writeFileSync('build/'+filename+'Pixels',r.pixels)
}
render(s,'painted')
