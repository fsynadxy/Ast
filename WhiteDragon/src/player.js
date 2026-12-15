const fs=require('fs')
fs.writeFileSync('out/Player.html',fs.readFileSync('src/view.html','utf8').replace('@@MP4@@',fs.readFileSync('out/WhiteDragon.mp4').toString('base64')))
