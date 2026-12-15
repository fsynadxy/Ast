# 白龙少女动画交接

请先进入 WhiteDragon/ 目录，以下路径均相对于该目录。

用户希望尽可能还原 reference/original.png 的五官、浅粉色调和原画线条，手机能直接看。reference/WhiteDragon-Mobile.mp4 是当前 6 秒 30fps 成片，先保留作对照。下一步修改方向请以用户新要求为准。用中文沟通。

## 现状
参考 YYY-ZSJ/svg-live2d 的思路，已有 111 个可见部件，分区与发束参考在 Data。out/WhiteDragon.svg 是静态路径和渐变素材，约 45 MB，避免整份读入对话。保留 build/id 二进制标签图，不能当缓存删掉。画布 2244×2804，动作局部坐标 1408×1759。多个部件共用网格权重。动画由 resvg 栅格化后交给 C++ 自定义网格渲染，HTML 仅播放内嵌视频。无需原 Skill。包内从现有 SVG 开始渲染，未包含最初的拆图流程、PSD 或原生 Live2D / Spine 工程。

## 开始
先读 使用说明.txt 和 render.sh。Linux，Node 22、npm、g++、FFmpeg 含 libx264。首次 npm ci 需要网络。根目录运行 bash render.sh 后运行 node src/testpose.js。归零对照静态 SVG 最大差预期为 0，Cycle endpoint 应为 true。无法执行时说明缺失依赖，区分实测和推测。

动作幅度看 src/strength.txt，曲线看 src/rig.hpp，遮挡、权重和补画看 src/render.cpp、src/join.js，眨眼看 src/eyes.js。检查约 1.72 秒及 4.81 秒的睫毛和前发、左翼与发丝交界、尾巴经过裙摆时的补画边缘。大幅运动可能露出未画区域。保持全身入镜，检查角尖和翼尖。默认高清输出 1600×2000。手机文件另执行 bash mobile.sh 生成到 out，保留 reference 中的旧版。
