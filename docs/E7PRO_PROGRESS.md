# E7 Pro 移植 · 实施进度（分支 feature/e7pro-port）

基线：`feature/hyperapps-runtime` @ `9c4b145`。设备已断开，本文件记录的是**离线改动**，
真机项一律待验。

## 已完成

### native/player.c（机型化，编译已通过）
`-DPLAYER_DEVICE=1` = E7 Pro，默认 `0` = X5（行为不变）。检查命令：
`zig cc -target x86_64-linux-gnu -c -DPLAYER_DEVICE={0,1} -Inative native/player.c`（均无输出＝通过），
交叉 `-target arm-linux-gnueabihf.2.23 -DPLAYER_DEVICE=1` 亦通过。

常量块（约 179 行）：`FB_REQUIRE_BPP/_STR`、`FB_BYTES_PER_PIXEL`、`FB_VIDFMT`、
`DECODER_THREADS`、`AUDIO_BACKEND_ALSA`、`VIDEO_PIPE_WANT`（E7Pro 8MB / X5 20MB）、
`AUDIO_OUT_PATH`。
改动点：fb 位深校验、`fb_blit` 行偏移与拷贝长度、滤镜链（E7Pro 用
`scale/pad,format=rgb565le`，**去掉 transpose/hflip/vflip**，`buffers` 恒 1 → 单块写入）、
两处帧缓冲 malloc、视频 pipe 容量与诊断日志、两处 `-threads`、
`spawn_aplay()` 新增 `#if AUDIO_BACKEND_ALSA` 分支（ffmpeg 读 `-i -` 的 s16le →
`-f alsa`，**保留 `-nostdin`** 防抢 fd0，不用 `/dev/fd/0`）、
`probe_alsa_buffer()` 名义 0.5s 回退、`js_info()` 输出 `audioBackend` 且 `aplay` 字段改指
`AUDIO_OUT_PATH`（字段名保留，前端在读）、fb 失败文案用 `FB_REQUIRE_BPP_STR`。

### 新增文件
- `tools/build-e7pro.sh`：Bootlin `armv7-eabihf--uclibc--stable-2024.05-1`（`.tar.xz`，
  `TOOLCHAIN_NAME`/`TOOLCHAIN_DIR`/`CACHE_DIR` 可覆盖），gcc 前缀用 `find bin -name '*-gcc'`
  探测；编译 7 个产物（httpd、updater、http controller、local_ops、epub、player `-DPLAYER_DEVICE=1`、fs）；
  自检 Machine=ARM + `Tag_ABI_VFP_args` + NEEDED 无 `libc.so.6`/`ld-linux` + `custom_init_jsapis`；
  装入 `libs/` 根；`libs/libjsapi_fs.so` 已改由 `native/fs_plugin.c` 以 uClibc-ng 工具链重编并随包提供
  （不再移除 glibc 版，仓库已含 fs 源码）。
- `.github/workflows/e7pro.yml`：仅 `feature/e7pro-port` + `workflow_dispatch`；Node 16、
  `aiot-vue-cli@1.0.32`、缓存 `.toolchain-cache`、跑 build-e7pro.sh、写 BuildInfo（含
  **`target: 'e7pro'`**）、`npm run check`、`build:prod`、artifact `hyperfile-amr-e7pro`、
  rolling release tag `E7PRO-CHANNEL`。
- `src/compat/device-profile.js`：`DEVICE_PROFILES.e7pro`（logical 480×640、
  viewPortWidth 480、uiRotation 0、media 能力）、`getDeviceProfile()`、`pageStyles()`、
  `logicalScreenEvent()`。**不用** haasui 的 `profileFromFalconConfig`——其"宽<高⇒横屏"启发式
  会把 E7 Pro 误判成 uiRotation=270，且 `readConfiguration` 需宿主适配层（设备无此入口）。
- `docs/E7PRO_PORT.md`：平台约束、已排除路线、C/A/B 视频方案、待验清单。

### 已改文件
- `.github/workflows/build.yml`：`app-build` 加 `if: github.ref != 'refs/heads/feature/e7pro-port'`。
- `src/pages/video-player/video-player.vue`：`VIDEO_FB_RECT_LANDSCAPE` +
  `resolveVideoRect(info)`（fb 宽<高 → transpose 0、满宽、16:9 高、留 120px 控制区）+
  data `fbRect` + `applyDeviceGeometry()`（竖向机型 fps 上限 18）+ `openPlayer` 用 `this.fbRect`。
  `<script>` 块已用 node 校验可解析。
- `src/app.js`：`onLaunch` 读 `BuildInfo.target` → `getDeviceProfile()` →
  `this.setViewPort(layout.viewPortWidth)`（try/catch + typeof 守卫），并挂
  `globalThis.$deviceProfile`。X5 构建无 target 字段 → 完全 inert。

### 本轮几何收尾
- `package.json` 新增 `"build:native:e7pro": "bash tools/build-e7pro.sh"`。
- 删除草稿 `src/device-profiles.e7pro.js`（已被 `src/compat/device-profile.js` 取代）。
- `.gitignore` 新增 `native/dist-e7pro/`、`.toolchain-cache/`。
- `src/compat/device-profile.js` 新增 `textGeometry(profile)`：文本区尺寸由画像宽高按
  readex-nt 原公式推导（`800-68-76-32=624`、`254-24=230`，两值与原常量逐字吻合，
  故只需换屏幕尺寸）。E7 Pro 得 304×616，X5 无画像 → 回落 624×230。
- `src/pages/reader/reader.vue`：`TEXT_WIDTH/TEXT_HEIGHT` 常量删除，改为
  `readerTextGeometry()` + computed `linesPerPage/unitsPerLine` 取用。
- `src/utils/Bookshelf.js`：同步改用 `textGeometry()`，保证入架分页与阅读同尺寸
  （否则页码/进度错位）。
- `README.md`：新增"听力宝 E7 Pro 移植"段（uClibc、16bpp 无双缓冲、无 aplay、
  无 VDEC、构建入口、真机待验声明）。

## 竖屏 MIUI 风格桌面（本轮新增）

设备已确认图标全部为**浅色**（实测 PNG 解码统计：settings 亮度 226、folder 237、
video 238、play_arrow 255、apps 238、menu_book 221；不透明占比 11%–49%），因此走
**深色磁贴**方向，图标无需重绘即可见。

### 设计约束（重要）
本仓库**零使用** `box-shadow`/`linear-gradient`/`transition`/`animation`/
`letter-spacing`，仅 1 处 `transform`。Falcon 是受限 Vue/QuickJS 宿主，不是浏览器，
参考资料明确"只用当前构建器支持的 CSS 子集，显式 flex-direction，不要假设继承、
复杂选择器、定位或动画能力"。因此这套 MIUI 风格只用已验证子集实现：
- 无阴影 → 用**分层深色卡片 + rgba 白色叠加**表达层次（0.06 / 0.09 / 0.14 三档）
- 无渐变 → 壁纸上叠**纯黑半透明压暗层** `.p-scrim`（rgba(6,6,10,0.62)）保证白字对比
- MIUI 观感靠：超大字号时钟（82px/行高 86）、大圆角（22–29px）、胶囊按钮、底部通栏 Dock

### 布局（480×640，自上而下）
| 区块 | 类名 | 尺寸 |
| --- | --- | --- |
| 状态栏 | `.p-status` | 480×30（左 HyperApps / 右时刻） |
| 主时钟 | `.p-hero` | 480×128（`p-hero-time` 82px + 日期·问候语 17px） |
| 快捷磁贴 | `.p-tiles` | 480×104，5 个 `.p-tile` 82×104，圆角 22 |
| 分区标题 | `.p-section-head` | 480×34（标题 + 胶囊切换按钮） |
| 应用网格 | `.p-grid-scroll` | flex:1，每行 4 个 `.p-app` 102×96，圆角 20 |
| Dock | `.p-dock` | 480×84，4 个 100×58 胶囊，主操作 `#2655ff` |
| Toast | `.p-toast` | absolute，left 40 / top 552 / 宽 400 |

磁贴图标 34px、应用图标 30px（容器 46px 圆角 14）、Dock 图标 28px。

### 实现方式
`desktop.vue` 新增**并列的竖屏分支**（`v-if="isPortrait"`），横屏原分支
（`.stage-main`/`.stage-side`）改为 `v-if="!isPortrait"`，**X5 的 DOM 与样式逐字未动**。
- `isPortrait`：仅当 `globalThis.$deviceProfile` 存在且 `logicalHeight > logicalWidth`
  为真。X5 构建不写 `BuildInfo.target` → 无画像 → `false` → 完全走原路径。
- 几何集中在 `<script>` 顶部：`PORTRAIT_WIDTH/HEIGHT`、`PORTRAIT_SHORTCUTS`、
  `portraitGeometry()`（读画像，缺失回落 480×640）。
- `wallpaperStyle` 改为按 `isPortrait` 选目标框（竖屏 480×640 / 横屏 710×254），
  横屏数值与原式等价。
- 新增 computed：`dateText`（"12月21日 周一"）、`greeting`（按时段五档）、
  `shortcuts`、`appGridRows`（竖屏每行 4 个，横屏 2 个）。
- 新增 methods：`openShortcut`（文件/视频先回主界面 `index`，避免空参进播放页；
  书架→`shelf`、组件→`component-manager`、设置→`app-store-settings`）、
  `openNotifications`、`goHome`。
- 校验：div 39/39 闭合、scroller 2/2、CSS 花括号 67/67、`<script>` 块 `node --check` 通过。

### 顺带修掉的撑破风险
- `reader.vue` `.toc-panel` `width:720px` → `width:90%; max-width:720px`
  （竖屏 480 宽下原值直接溢出；X5 上 90%×800=720 与原值一致，无回归）。
- 欢迎页保留 X5 原始布局；竖屏时通过动态样式收窄内边距、字标与确认按钮，
  不再依赖 581px 字标在小屏上自动收缩。

## 设备间文件分享（本轮新增）

原共享页只做设备发现（UDP beacon 列 ip/port/name），无实际传输。本轮补完两台
HyperFile 设备之间的浏览 / 下载 / 上传。关键约束：Falcon 宿主无 fetch/XHR，前端
发不了 HTTP，故传输全部落在 native。

### 新增文件
- `native/peer_transfer.c` + `native/peer_transfer.h`：对端 HTTP 客户端 + 串行作业
  队列（单 worker 线程、12 槽 job、8 槽会话缓存 TTL 25200）。走 `http_server.c`
  已有协议：`POST /api/auth/login`（头 `X-HyperFile-Code` 换 `HFSESSION`）、
  `GET /api/files`、`GET /api/download`、`PUT /upload`。公开
  `hf_peer_configure/browse_start/download_start/upload_start/job_cancel/
  listing_json/jobs_json/transfer_stop`。安全：只认点分 IPv4；下载 `O_EXCL` +
  `unique_local_name` 防覆盖；上传经 `hf_fm_resolve_file` 锁死在共享根内；listing
  做 JSON 平衡校验 + 192KiB 上限；访问码绝不进返回 UI 的 JSON。全程用
  `hf_ascii.h`，不引 `<ctype.h>`。

### 已改文件
- `native/http_controller_plugin.c`：`#include "peer_transfer.h"`；`start` 里
  `peer_configure_root(DEFAULT_UPLOAD_DIR)`（对端锁定共享目录
  `/userdisk/Favorite/HyperFile`，**不用** start 传入的 HTTP 根，避免越界读取）；
  `stop` 里 `hf_peer_transfer_stop()`；新增并注册 `peerBrowse/peerListing/
  peerFetch/peerPush/peerJobs/peerCancel` 六个 Promise 方法。
- `tools/build-e7pro.sh` [3/7] 与 `tools/build-httpd.sh`：http 插件产物编译清单补
  `peer_transfer.c`、`file_manager.c`，并加 `-lpthread`。
- `api-mock/hyperfile_http.js`：补六个 peer mock + 两台假设备，虚拟时钟推进浏览
  完成与传输进度，返回结构与 native 一致。
- `src/pages/index/index.vue`：设备行加「配对」按钮（弹窗输对端访问验证码）；
  删除"目前仅支持设备发现，文件传输功能随后接入"文案；新增"设备间分享"卡片
  （远端列表：进入/上级/接收；本机文件：发送；传输进度条与取消），轮询走
  `peerListing`/`peerJobs`。样式仅用受限 CSS 子集（无 shadow/gradient/transition）。

### 验证（本机 x86，未上真机）
- 三源文件（plugin + peer_transfer + file_manager）`cc -fsyntax-only` 与链接自检：
  仅宿主 `JS_*` 未定义，模块间 `hf_fm_`/`hf_peer_` 全部满足、无重复定义。
- 闭环回环测试：同进程起真服务端（root A）+ 对端客户端（root B）打 127.0.0.1，
  浏览列出对端文件、下载字节一致、上传字节一致、错误访问码被拒 —— 全 PASS。
- 该测试暴露并修复真 bug：`hf_peer_jobs_json` 把每条 job `snprintf` 进临时缓冲
  却漏了拷回 `out`（只累加长度），致进度 JSON 恒为空、前端轮询不到进度。
- 既有 `tools/test-http-server.py` 在纯 HEAD（暂存本轮全部改动后）同样于 download
  子目录路径断言 400，属本机 macOS 环境既有差异，非本轮回归。

### 真机待验
两台 E7 Pro 实测互传；`libjsapi_hyperfile_http.so`（新增 peer 符号 + pthread）能否被
宿主加载；发现端口 37845 与 HTTP 8080 在多设备下的并发；配对后长传输的取消响应。

## 待做
1. **其余页面竖屏真机走查**：主界面导航、文件/应用管理详情面板、确认对话框和关于页
   已加入竖屏布局；书架改为上方书籍列表、下方详情；阅读器、文本查看器和图片查看器
   的内容宽高按设备画像计算（X5 仍为 624×230）；视频播放器增加竖屏上下控制栏与居中
   视频区域，仍需真机确认画面与触控坐标。
2. `npm run check` 仍待 CI 首轮验证；`libs/libjsapi_fs.so` 已由 `native/fs_plugin.c` 重编并随包提供，
   不再缺失。本机在 Node.js 26.13.1 下被全局 `aiot-cli` 的 `http_parser` 依赖错误提前阻断，
   改动页脚本语法检查与 X5/E7 Pro 几何断言已通过。
3. 正式交付前确定 AppID 策略：沿用 `8026111800000002`（保数据、幂等升级）还是
   移植期用独立诊断 AppID（见 E7PRO_PORT.md §5），二者需二选一。
4. 真机待验（见 E7PRO_PORT.md §4）：软解帧率、`ffmpeg -f alsa` 出声与时钟、
   uClibc 产物能否被宿主加载、`import('fs')` 是否命中内置模块、触控坐标不二次旋转、
   覆盖安装后旧 native 是否驻留；**竖屏桌面的实际渲染**（字体是否有 MiSans、
   `letter-spacing` 已撤、`object-fit` 与 `text-overflow` 表现、无 `box-shadow`
   下层次是否够）同样待验。
5. 推送仍未完成：本机无 `gh`、无 SSH 密钥、凭据管理器无 GitHub 凭据，
   上次推送弹窗被取消。提交 `81a0869` 已在本地分支 `feature/e7pro-port`。

