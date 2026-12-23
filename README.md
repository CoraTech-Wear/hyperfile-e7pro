# HyperFile
专为Youdao词典笔设备设计的文件管理App.

支持局域网 Web 端文件上传与下载、本地文件管理和应用管理。网页的“应用管理”可启动已安装应用、按应用清单权限卸载，以及上传并安装 AMR；设备端的“应用”板块提供 HyperMail 快捷启动（App ID `8026111800000003`）和已安装应用管理，每个应用均可快速打开其 MiniApp 包目录。卸载入口仅对清单明确支持卸载的应用开放。应用列表从 `/userdisk/miniapp/data/mini_app/pkg/packages.json` 读取，安装、启动和卸载均通过 `miniapp_cli` 执行。

- 图片文件可在独立查看页等比适配与缩放；任意文件均可打开有大小上限的文本/十六进制预览，JSON/XML 支持结构树，常见代码格式提供语法着色。TXT 的分页阅读器和书架入口保持独立。

(C)2026, CoraTech Workspace


## X5 视频播放（开发分支）

视频播放使用独立的 Falcon 原生 JSAPI 插件，而不是依赖网页 `<video>`：
- 原生 C 播放器调用设备自带的 `/usr/bin/ffmpeg` 软解码，并将画面写入 `/dev/fb0`；音频经 `/usr/bin/aplay` 输出。
- 播放器实现基于 [56dz/PenBili-CVI](https://github.com/56dz/PenBili-CVI) 的 X5 原生播放器，遵循 GPL-3.0；HyperFile 本身也采用 GPL-3.0。
- 当前目标设备为 X5（ARMv7 hard-float、glibc 2.23、800×254 逻辑屏幕）。不应将该 framebuffer 后端直接用于 X6/X7/Rockchip。
- 播放页面预留左侧 348px 控制区，右侧 452×254 作为画面区域；默认 24fps。当前入口面向本地视频文件，支持格式取决于设备 FFmpeg 的 demuxer/decoder 构建。

构建顺序：

```bash
npm run build:native:video
npm run build
```

生成的 `libs/libjsapi_player.so` 会随 AMR 打包。设备需确认 `/usr/bin/ffmpeg`、`/usr/bin/aplay` 可执行，且 `/dev/fb0` 为可写 32bpp framebuffer。尚未在 X5 实机完成本分支的编译和播放验证；不要把成功打包等同于实机播放成功。

## 听力宝 E7 Pro 移植（分支 `feature/e7pro-port`）

第二目标设备为网易有道听力宝 E7 Pro（Rockchip RV1106G，单核 Cortex-A7）。它与 X5 不兼容，原因在 C 库与显示后端：

- 系统为 Buildroot 2021.11 / Linux 5.10.160 / armv7l 硬浮点，C 库是 **uClibc-ng 1.0.43**（loader `/lib/ld-uClibc.so.0`）。仓库里原有的 `libs/*.so` 全部链接 glibc 的 `libc.so.6`，在该 rootfs 上无法加载，因此必须重新交叉构建，不能复用。
- 显示为 `/dev/fb0` **480×640 @16bpp RGB565**，`stride=960`、`virtual_size` 等于可见尺寸 ⇒ 无双缓冲、不支持 fb pan；X5 那套 32bpp + pan 双缓冲的写法在这里不成立。
- 音频有 ALSA（`libasound.so.2`）但**没有 aplay**，所以出声改用设备自带 `ffmpeg -f alsa`。
- RV1106 只有 VEPU（编码）没有 VDEC，**不存在硬件解码**，视频只能软解；播放器据此把输出压到 480×360 以内并把目标帧率降到 18fps。

构建方式与 X5 不同：Zig 0.17 没有 uClibc 目标，改用 Bootlin 预编译工具链，由 `.github/workflows/e7pro.yml` 在本仓库的这条分支上执行。

```bash
npm run build:native:e7pro   # 拉取/复用工具链，按 PLAYER_DEVICE=1 重建全部 native
npm run build                # 打包 AMR
```

`tools/build-e7pro.sh` 会自检产物的 `Machine=ARM`、硬浮点标记、`NEEDED` 不含 `libc.so.6`，并确认 `custom_init_jsapis` 已导出；`libs/libjsapi_fs.so` 由 `native/fs_plugin.c` 用 uClibc-ng 工具链重编，随包提供 ES 模块 `fs`（readdir/stat/exists/mkdir/rm/unlink/readFile/writeFile）。机型差异集中在 `native/player.c` 顶部的 `PLAYER_DEVICE` 常量块与 `src/compat/device-profile.js`，页面里不散落型号分支。

⚠️ 截至本次改动，设备已从工作机断开，**所有真机结论均为待验**：软解实际帧率、`ffmpeg -f alsa` 能否出声与时钟、uClibc 产物能否被宿主加载、`import('fs')` 是否命中内置模块、480×640 视口与触控坐标、以及桌面页（按 710×254 横屏条带整页设计，竖屏需重排）的显示效果，都需在接回设备后逐项确认。详见 [docs/E7PRO_PORT.md](<docs/E7PRO_PORT.md>) 与 [docs/E7PRO_PROGRESS.md](<docs/E7PRO_PROGRESS.md>)。
