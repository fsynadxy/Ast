# 白龙少女动画交接

请先进入 WhiteDragon/ 目录，以下路径均相对于该目录。

用户希望尽可能还原 reference/original.png 的五官、浅粉色调和原画线条，手机能直接看。reference/WhiteDragon-Mobile.mp4 是旧的 6 秒待机版，保留作对照。现行版本是配合歌曲 0:52–1:19 高潮段的 27 秒短片，编舞写在 src/rig.hpp 的 tl::Timeline，音乐文件不进仓库，渲染时用 MUSIC= 指定。下一步修改方向请以用户新要求为准。用中文沟通。

## 现状
参考 YYY-ZSJ/svg-live2d 的思路，已有 111 个可见部件，分区与发束参考在 Data。out/WhiteDragon.svg 是静态路径和渐变素材，约 45 MB，避免整份读入对话。保留 build/id 二进制标签图，不能当缓存删掉。画布 2244×2804，动作局部坐标 1408×1759。多个部件共用网格权重。双手和四片花瓣是独立图层，背后由 src/fill.js 推补；大动作附近的头发用加宽的权重跟随，网格另有防折叠松弛。动画由 resvg 栅格化后交给 C++ 自定义网格渲染，HTML 仅播放内嵌视频。无需原 Skill。包内从现有 SVG 开始渲染，未包含最初的拆图流程、PSD 或原生 Live2D / Spine 工程。

## 开始
先读 使用说明.txt 和 render.sh。Linux，Node 22、npm、g++、FFmpeg 含 libx264。首次 npm ci 需要网络。根目录运行 bash render.sh 后运行 node src/testpose.js。归零对照静态 SVG 最大差预期为 0，Cycle endpoint（第 0 帧对第 810 帧）应为 true。build/dance 加 folds 参数逐帧检查网格折叠，加 track 参数输出关键点轨迹。无法执行时说明缺失依赖，区分实测和推测。

动作幅度看 src/strength.txt，曲线看 src/rig.hpp，遮挡、权重和补画看 src/render.cpp、src/join.js、src/fill.js，眨眼看 src/eyes.js。检查 4.3、10.7、17.1 秒眨眼和 22.3–24.1 秒半闭时的睫毛和前发、左翼与发丝交界、尾巴经过裙摆时的补画边缘、双手转动时露出的推补区。大幅运动可能露出未画区域。保持全身入镜，检查角尖和翼尖。默认高清输出 1600×2000。手机文件另执行 bash mobile.sh 生成到 out，保留 reference 中的旧版。
