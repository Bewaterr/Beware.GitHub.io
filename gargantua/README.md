# 视界之外

一部 30 秒、3840×2160、24 fps 的短片。

黑洞参考《星际穿越》的引力透镜影像，但画面、飞船、配乐和朗诵都是这次新做的。没有使用影片原声，也没有使用布兰德教授的原片对白。

## 成片

`horizon_ring_4k.mp4`

## 制作

- `horizon_ring.blend`：Blender 场景，含环形飞船、吸积盘和镜头路径。用 Blender 4.5 打开。
- `build_scene.py`：重建上述场景。
- `render_bh.cpp`：按每个像素、每个观察角度积分史瓦西零测地线。光线在接近视界时弯曲，吸积盘因此在阴影上方和下方形成透镜像，并带有多普勒明暗和引力红移。
- `render_frames.sh`：输出 720 帧 4K 画面。
- `make_audio.py`：原创管风琴与弦乐，加上英文朗诵。

这台机器没有可用的 GPU。Blender Cycles 在 CPU 上无法在可接受时间内完成 720 帧 4K 的多次折射透镜。所以飞船和镜头在 Blender 里搭建，弯曲光线按观察角逐像素计算后再合成进成片。

## 朗诵

The horizon does not hurry. We do.

Every minute we remain, the world we left grows older.

If light can bend around the dark, so can a promise.

Hold the ring steady. The way home is on the far side of fear.
