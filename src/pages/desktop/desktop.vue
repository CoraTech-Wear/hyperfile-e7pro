<template>
  <div class="stage-page">
    <!-- 竖屏机型（如 E7 Pro 480×640）：MIUI 深色风格桌面 -->
    <div class="p-root" v-if="isPortrait">
      <div class="p-wallpaper-clip">
        <image
          class="p-wallpaper-image"
          :src="wallpaperSource"
          :style="wallpaperStyle"
          @load="onWallpaperLoad"
          @error="onWallpaperError"
        />
      </div>
      <div class="p-scrim"></div>

      <div class="p-status">
        <text class="p-status-app desktop-text">HyperApps</text>
        <text class="p-status-time desktop-text">{{ timeText }}</text>
      </div>

      <div class="p-hero">
        <text class="p-hero-time desktop-text">{{ timeText }}</text>
        <div class="p-hero-sub">
          <text class="p-hero-date desktop-text">{{ dateText }}</text>
          <text class="p-hero-dot desktop-text">·</text>
          <text class="p-hero-greet desktop-text">{{ greeting }}</text>
        </div>
      </div>

      <div class="p-tiles">
        <div class="p-tile" v-for="item in shortcuts" :key="item.key" @click="openShortcut(item)">
          <image class="p-tile-icon" :src="item.icon" />
          <text class="p-tile-label desktop-text">{{ item.label }}</text>
        </div>
      </div>

      <div class="p-section-head">
        <text class="p-section-title desktop-text">{{ mode === 'launcher' ? '全部应用' : '已安装应用' }}</text>
        <div class="p-section-btn" @click="toggleMode">
          <text class="p-section-btn-text desktop-text">{{ mode === 'launcher' ? '时钟' : '全部' }}</text>
        </div>
      </div>

      <scroller class="p-grid-scroll" scroll-direction="vertical" show-scrollbar="false">
        <div class="p-grid" v-if="appGridRows.length > 0">
          <div class="p-grid-row" v-for="(row, rowIndex) in appGridRows" :key="rowIndex">
            <div class="p-app" v-for="app in row" :key="app.appid" @click="launchApp(app)">
              <div class="p-app-box">
                <image class="p-app-icon" src="/assets/icons/package.png" />
              </div>
              <text class="p-app-name desktop-text">{{ app.name || app.appid }}</text>
            </div>
          </div>
        </div>
        <text class="p-empty desktop-text" v-else>{{ appsError ? '应用列表读取失败' : '暂无已安装应用' }}</text>
      </scroller>

      <div class="p-dock">
        <div class="p-dock-item" @click="refreshApps">
          <image class="p-dock-icon" src="/assets/icons/refresh.png" />
        </div>
        <div class="p-dock-item" @click="loadWallpaper">
          <image class="p-dock-icon" src="/assets/icons/image.png" />
        </div>
        <div class="p-dock-item" @click="openNotifications">
          <image class="p-dock-icon" src="/assets/icons/info.png" />
        </div>
        <div class="p-dock-item p-dock-main" @click="goHome">
          <image class="p-dock-icon" src="/assets/icons/apps.png" />
        </div>
      </div>

      <div class="p-toast" v-if="toast">
        <text class="p-toast-text desktop-text">{{ toast }}</text>
      </div>
    </div>

    <div class="stage-main" v-if="!isPortrait">
      <div class="wallpaper-clip">
        <image
          class="wallpaper-image"
          :src="wallpaperSource"
          :style="wallpaperStyle"
          @load="onWallpaperLoad"
          @error="onWallpaperError"
        />
      </div>

      <div class="glass-layer"></div>

      <div class="dim-layer" v-if="mode === 'launcher'"></div>

      <div class="home-layer" v-if="mode === 'home'">
        <div class="clock-group">
          <text class="clock-time desktop-text">{{ timeText }}</text>
          <text class="clock-weekday-en desktop-text">{{ weekdayEn }}</text>
          <text class="clock-weekday-cn desktop-text">{{ weekdayCn }}</text>
        </div>
        <div class="music-capsule" @click="onMusicTap">
          <image class="music-icon" src="/assets/desktop/play_arrow.png" />
          <text class="music-title desktop-text">{{ musicTitle }}</text>
        </div>
      </div>

      <div class="launcher-layer" v-else>
        <text class="launcher-title desktop-text">应用</text>
        <scroller class="launcher-scroll" scroll-direction="vertical" show-scrollbar="false">
          <div class="launcher-rows" v-if="appRows.length > 0">
            <div class="launcher-row" v-for="(row, rowIndex) in appRows" :key="rowIndex">
              <div class="launcher-card" v-for="app in row" :key="app.appid" @click="launchApp(app)">
                <div class="launcher-icon-box">
                  <image class="launcher-app-icon" src="/assets/icons/package.png" />
                </div>
                <text class="launcher-app-name desktop-text">{{ app.name || app.appid }}</text>
              </div>
            </div>
          </div>
          <text class="launcher-empty desktop-text" v-else>暂无已安装应用</text>
        </scroller>
      </div>

      <div class="stage-toast" v-if="toast">
        <text class="toast-label desktop-text">{{ toast }}</text>
      </div>
    </div>

    <div class="stage-side" v-if="!isPortrait">
      <div class="side-primary" @click="toggleMode">
        <div class="side-ring-outer">
          <div class="side-ring-inner"></div>
        </div>
      </div>
      <div class="side-pill"></div>
    </div>
  </div>
</template>

<script>
import { fs } from '../../utils/FileSystem/FileSystem.js'

const OWN_APP_ID = '8026111800000002'
const DEFAULT_WALLPAPER = '/assets/desktop/wallpaper.jpg'
const WALLPAPER_CONFIG_FILE = '/userdisk/HyperApps_Root/config/desktop.json'
const VIEW_WIDTH = 710
const VIEW_HEIGHT = 254
const DEFAULT_DIMENSIONS = { width: 1420, height: 888 }
const WEEKDAY_EN = ['SUN', 'MON', 'TUE', 'WED', 'THU', 'FRI', 'SAT']
const WEEKDAY_CN = ['周日', '周一', '周二', '周三', '周四', '周五', '周六']

// 竖屏机型（E7 Pro 480×640）的桌面几何。集中在此处，页面样式只用类名读取，
// 不散落型号判断。尺寸取自 src/compat/device-profile.js 的画像值，若画像缺失
// 则退回 480×640（本分支唯一目标机型）。
const PORTRAIT_WIDTH = 480
const PORTRAIT_HEIGHT = 640
const PORTRAIT_SHORTCUTS = [
  { key: 'files', label: '文件', icon: '/assets/icons/folder.png', page: 'index' },
  { key: 'shelf', label: '书架', icon: '/assets/icons/menu_book.png', page: 'shelf' },
  { key: 'video', label: '视频', icon: '/assets/icons/video.png', page: 'index' },
  { key: 'apps', label: '组件', icon: '/assets/icons/apps.png', page: 'component-manager' },
  { key: 'settings', label: '设置', icon: '/assets/icons/settings.png', page: 'app-store-settings' },
]

function portraitGeometry() {
  const layout = globalThis.$deviceProfile && globalThis.$deviceProfile.layout
  return {
    width: (layout && layout.logicalWidth) || PORTRAIT_WIDTH,
    height: (layout && layout.logicalHeight) || PORTRAIT_HEIGHT,
  }
}

function pad2(value) {
  return value < 10 ? '0' + value : String(value)
}

function isDirectory(stat) {
  if (!stat) return false
  if (typeof stat.isDirectory === 'function') return stat.isDirectory()
  return stat.isDirectory === true
}

function toByteArray(value) {
  if (!value) return null
  if (typeof ArrayBuffer !== 'undefined' && value instanceof ArrayBuffer) return new Uint8Array(value)
  if (typeof ArrayBuffer !== 'undefined' && ArrayBuffer.isView && ArrayBuffer.isView(value)) {
    return new Uint8Array(value.buffer, value.byteOffset || 0, value.byteLength || value.length || 0)
  }
  if (typeof value.byteLength === 'number' && typeof value.buffer !== 'undefined') {
    return new Uint8Array(value.buffer, value.byteOffset || 0, value.byteLength)
  }
  if (Array.isArray(value)) return Uint8Array.from(value)
  if (typeof value.length === 'number') return Uint8Array.from(value)
  return null
}

function parsePngSize(bytes) {
  if (bytes.length < 24) return null
  if (bytes[0] !== 0x89 || bytes[1] !== 0x50 || bytes[2] !== 0x4E || bytes[3] !== 0x47) return null
  const width = ((bytes[16] << 24) | (bytes[17] << 16) | (bytes[18] << 8) | bytes[19]) >>> 0
  const height = ((bytes[20] << 24) | (bytes[21] << 16) | (bytes[22] << 8) | bytes[23]) >>> 0
  if (!width || !height) return null
  return { width: width, height: height }
}

function parseJpegSize(bytes) {
  if (bytes.length < 4 || bytes[0] !== 0xFF || bytes[1] !== 0xD8) return null
  let index = 2
  while (index + 9 < bytes.length) {
    if (bytes[index] !== 0xFF) {
      index++
      continue
    }
    let marker = bytes[index + 1]
    while (marker === 0xFF) {
      index++
      marker = bytes[index + 1]
    }
    if (marker === 0xD8 || marker === 0x01 || (marker >= 0xD0 && marker <= 0xD7)) {
      index += 2
      continue
    }
    if (marker === 0xD9 || marker === 0xDA) break
    if (index + 4 >= bytes.length) break
    const length = (bytes[index + 2] << 8) + bytes[index + 3]
    if (length < 2) break
    const isStartOfFrame = marker >= 0xC0 && marker <= 0xCF && marker !== 0xC4 && marker !== 0xC8 && marker !== 0xCC
    if (isStartOfFrame) {
      if (index + 9 >= bytes.length) break
      const height = (bytes[index + 5] << 8) + bytes[index + 6]
      const width = (bytes[index + 7] << 8) + bytes[index + 8]
      if (width && height) return { width: width, height: height }
      break
    }
    index += 2 + length
  }
  return null
}

export default {
  name: 'desktop',
  data() {
    return {
      mode: 'home',
      now: new Date(),
      clockTimer: null,
      toast: '',
      toastTimer: null,
      apps: [],
      appsError: '',
      wallpaperPath: '',
      wallpaperSource: DEFAULT_WALLPAPER,
      wallpaperMode: 'asset',
      wallpaperUseCustom: false,
      wallpaperDims: { width: DEFAULT_DIMENSIONS.width, height: DEFAULT_DIMENSIONS.height },
      wallpaperGeneration: 0,
      appsGeneration: 0,
      musicTitle: '标题标题'
    }
  },
  computed: {
    timeText() {
      return pad2(this.now.getHours()) + ':' + pad2(this.now.getMinutes())
    },
    weekdayEn() {
      return WEEKDAY_EN[this.now.getDay()] || ''
    },
    weekdayCn() {
      return WEEKDAY_CN[this.now.getDay()] || ''
    },
    // 竖屏判定只看画像的逻辑宽高；X5 无画像 → false → 走原有横屏条带分支。
    isPortrait() {
      const geo = portraitGeometry()
      return Boolean(globalThis.$deviceProfile) && geo.height > geo.width
    },
    dateText() {
      return (this.now.getMonth() + 1) + '月' + this.now.getDate() + '日 ' + (WEEKDAY_CN[this.now.getDay()] || '')
    },
    greeting() {
      const hour = this.now.getHours()
      if (hour < 6) return '夜深了'
      if (hour < 11) return '早上好'
      if (hour < 14) return '中午好'
      if (hour < 18) return '下午好'
      return '晚上好'
    },
    shortcuts() {
      return PORTRAIT_SHORTCUTS
    },
    appGridRows() {
      const perRow = this.isPortrait ? 4 : 2
      const rows = []
      for (let i = 0; i < this.apps.length; i += perRow) {
        rows.push(this.apps.slice(i, i + perRow))
      }
      return rows
    },
    appRows() {
      const rows = []
      for (let i = 0; i < this.apps.length; i += 2) {
        rows.push(this.apps.slice(i, i + 2))
      }
      return rows
    },
    wallpaperStyle() {
      const dims = this.wallpaperDims || DEFAULT_DIMENSIONS
      const geo = this.isPortrait ? portraitGeometry() : { width: VIEW_WIDTH, height: VIEW_HEIGHT }
      const scale = Math.max(geo.width / dims.width, geo.height / dims.height)
      const width = dims.width * scale
      const height = dims.height * scale
      return {
        width: this.formatPx(width),
        height: this.formatPx(height),
        left: this.formatPx(-(width - geo.width) / 2),
        top: this.formatPx(-(height - geo.height) / 2)
      }
    }
  },
  methods: {
    onLoad() {
      this.refreshClock()
      this.startClock()
      this.loadWallpaper()
      this.refreshApps()
    },
    onShow() {
      this.refreshClock()
      this.startClock()
      this.loadWallpaper()
      this.refreshApps()
    },
    onHide() {
      this.stopClock()
    },
    onUnload() {
      this.wallpaperGeneration++
      this.appsGeneration++
      this.stopClock()
    },
    onDestroy() {
      this.wallpaperGeneration++
      this.appsGeneration++
      this.stopClock()
    },
    formatPx(value) {
      const rounded = Math.round(value * 100) / 100
      return (Math.abs(rounded) < 0.01 ? 0 : rounded) + 'px'
    },
    refreshClock() {
      this.now = new Date()
    },
    startClock() {
      this.stopClock()
      this.clockTimer = this.$page.setInterval(() => {
        this.refreshClock()
      }, 1000)
    },
    stopClock() {
      if (this.clockTimer !== null && this.clockTimer !== undefined) {
        this.$page.clearTimer(this.clockTimer)
        this.clockTimer = null
      }
    },
    toggleMode() {
      this.mode = this.mode === 'home' ? 'launcher' : 'home'
      if (this.mode === 'launcher') this.refreshApps()
    },
    openShortcut(item) {
      if (!item || !item.page) return
      // 视频/文件需要先在主界面选中具体文件，这里统一回主界面，避免空参进入播放页。
      if (item.key === 'video' || item.key === 'files') {
        $falcon.navTo('index')
        return
      }
      $falcon.navTo(item.page)
    },
    openNotifications() {
      $falcon.navTo('notifications')
    },
    goHome() {
      $falcon.navTo('index')
    },
    onMusicTap() {
      this.showToast('音乐控制暂未接入')
    },
    showToast(message) {
      this.toast = message
      if (this.toastTimer !== null && this.toastTimer !== undefined) {
        this.$page.clearTimer(this.toastTimer)
      }
      this.toastTimer = this.$page.setTimeout(() => {
        this.toast = ''
        this.toastTimer = null
      }, 2200)
    },
    async getNative() {
      const module = await import('hyperfile_local_ops')
      return module.default || module
    },
    async readImageDimensions(path) {
      try {
        const native = await this.getNative()
        if (!native || typeof native.readRange !== 'function') return null
        const raw = native.readRange(path, 0, 65536)
        const value = raw && typeof raw.then === 'function' ? await raw : raw
        const bytes = toByteArray(value)
        if (!bytes || bytes.length < 24) return null
        return parsePngSize(bytes) || parseJpegSize(bytes)
      } catch (e) {
        return null
      }
    },
    async loadWallpaper() {
      const generation = ++this.wallpaperGeneration
      let configured = ''
      try {
        const raw = await fs.readFile(WALLPAPER_CONFIG_FILE)
        const config = JSON.parse(String(raw || '{}'))
        if (config && typeof config.wallpaper === 'string') configured = config.wallpaper
      } catch (e) {
        configured = ''
      }
      if (generation !== this.wallpaperGeneration) return
      if (configured) {
        try {
          const stat = await fs.stat(configured)
          if (generation !== this.wallpaperGeneration) return
          if (!stat || isDirectory(stat)) configured = ''
        } catch (e) {
          configured = ''
        }
      }
      if (!configured) {
        this.applyDefaultWallpaper()
        return
      }
      const dims = await this.readImageDimensions(configured)
      if (generation !== this.wallpaperGeneration) return
      this.wallpaperPath = configured
      this.wallpaperUseCustom = true
      this.wallpaperDims = dims || DEFAULT_DIMENSIONS
      this.wallpaperMode = 'uri'
      this.wallpaperSource = configured.startsWith('file://') ? configured : 'file://' + configured
    },
    applyDefaultWallpaper() {
      this.wallpaperPath = ''
      this.wallpaperUseCustom = false
      this.wallpaperMode = 'asset'
      this.wallpaperDims = { width: DEFAULT_DIMENSIONS.width, height: DEFAULT_DIMENSIONS.height }
      this.wallpaperSource = DEFAULT_WALLPAPER
    },
    onWallpaperLoad() {
      // 图片正常显示，无需处理
    },
    onWallpaperError() {
      if (this.wallpaperUseCustom && this.wallpaperMode === 'uri') {
        this.wallpaperMode = 'path'
        this.wallpaperSource = this.wallpaperPath
        return
      }
      this.applyDefaultWallpaper()
    },
    async refreshApps() {
      const generation = ++this.appsGeneration
      try {
        const native = await this.getNative()
        const result = await native.listApps()
        if (generation !== this.appsGeneration) return
        const list = result && Array.isArray(result.apps) ? result.apps : []
        this.apps = list.filter((app) => app && app.appid && app.appid !== OWN_APP_ID)
        this.appsError = ''
      } catch (e) {
        if (generation !== this.appsGeneration) return
        this.apps = []
        this.appsError = e && e.message ? e.message : String(e)
      }
    },
    async launchApp(app) {
      if (!app || !app.appid) return
      try {
        const native = await this.getNative()
        await native.startApp(app.appid)
        this.showToast('正在启动：' + (app.name || app.appid))
      } catch (e) {
        this.showToast('启动失败：' + (e && e.message ? e.message : e))
      }
    }
  }
}
</script>

<style lang="less">
.stage-page {
  width: 100%;
  height: 100%;
  flex-direction: row;
  background-color: #000000;
  border-radius: 20px;
  overflow: hidden;
}
.stage-main {
  width: 710px;
  height: 254px;
  position: relative;
  flex-direction: column;
  flex-shrink: 0;
}
.wallpaper-clip {
  position: absolute;
  left: 0;
  top: 0;
  width: 710px;
  height: 254px;
  border-radius: 20px;
  overflow: hidden;
  background-color: #000000;
}
.wallpaper-image {
  position: absolute;
  left: 0;
  top: 0;
  width: 710px;
  height: 444px;
}
.glass-layer {
  position: absolute;
  left: 0;
  top: 0;
  width: 710px;
  height: 254px;
  border-radius: 20px;
  background-color: rgba(255, 255, 255, 0.1);
  border-width: 1px;
  border-color: rgba(255, 255, 255, 0.18);
}
.dim-layer {
  position: absolute;
  left: 0;
  top: 0;
  width: 710px;
  height: 254px;
  border-radius: 20px;
  background-color: rgba(0, 0, 0, 0.4);
}
.home-layer {
  position: absolute;
  left: 0;
  top: 0;
  width: 710px;
  height: 254px;
}
.clock-group {
  position: absolute;
  left: 13px;
  top: 22px;
  width: 179px;
  height: 153px;
}
.clock-time {
  position: absolute;
  left: 0;
  top: 0;
  width: 179px;
  height: 93px;
  color: #FFFFFF;
  font-size: 70px;
  font-weight: bold;
  line-height: 84px;
}
.clock-weekday-en {
  position: absolute;
  left: 0;
  top: 73px;
  width: 89px;
  height: 80px;
  color: #FFFFFF;
  font-size: 60px;
  font-weight: normal;
  line-height: 72px;
}
.clock-weekday-cn {
  position: absolute;
  left: 91px;
  top: 105px;
  width: 60px;
  height: 40px;
  color: rgba(255, 255, 255, 0.9);
  font-size: 30px;
  font-weight: bold;
  line-height: 38px;
}
.music-capsule {
  position: absolute;
  left: 13px;
  top: 175px;
  width: 120px;
  height: 40px;
  padding-left: 10px;
  padding-right: 10px;
  flex-direction: row;
  align-items: center;
  border-radius: 99px;
  background-color: rgba(0, 0, 0, 0.8);
  border-width: 1px;
  border-color: rgba(255, 255, 255, 0.6);
}
.music-icon {
  width: 24px;
  height: 24px;
  object-fit: contain;
  flex-shrink: 0;
}
.music-title {
  margin-left: 5px;
  color: #FFFFFF;
  font-size: 15px;
  font-weight: bold;
}
.launcher-layer {
  position: absolute;
  left: 0;
  top: 0;
  width: 710px;
  height: 254px;
  padding: 15px;
  flex-direction: column;
}
.launcher-title {
  width: 680px;
  height: 42px;
  color: #FFFFFF;
  font-size: 30px;
  font-weight: bold;
  line-height: 42px;
}
.launcher-scroll {
  width: 680px;
  height: 172px;
  margin-top: 10px;
  flex-direction: column;
}
.launcher-rows {
  width: 680px;
  flex-direction: column;
}
.launcher-row {
  width: 680px;
  height: 80px;
  margin-bottom: 10px;
  flex-direction: row;
}
.launcher-card {
  width: 220px;
  height: 80px;
  margin-right: 10px;
  padding: 10px 15px;
  flex-direction: row;
  align-items: center;
  border-radius: 20px;
  background-color: rgba(0, 0, 0, 0.2);
}
.launcher-icon-box {
  width: 65px;
  height: 65px;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
}
.launcher-app-icon {
  width: 44px;
  height: 44px;
  object-fit: contain;
}
.launcher-app-name {
  width: 115px;
  margin-left: 10px;
  color: #FFFFFF;
  font-size: 20px;
  font-weight: bold;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.launcher-empty {
  margin-top: 12px;
  color: rgba(255, 255, 255, 0.8);
  font-size: 18px;
}
.stage-toast {
  position: absolute;
  left: 180px;
  top: 202px;
  width: 350px;
  padding: 6px 12px;
  flex-direction: row;
  align-items: center;
  justify-content: center;
  border-radius: 16px;
  background-color: rgba(0, 0, 0, 0.8);
}
.toast-label {
  color: #FFFFFF;
  font-size: 14px;
}
.stage-side {
  width: 90px;
  height: 254px;
  padding: 10px;
  flex-direction: column;
  align-items: center;
  flex-shrink: 0;
}
.side-primary {
  width: 70px;
  height: 70px;
  border-radius: 35px;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  background-color: rgba(255, 255, 255, 0.15);
  border-width: 1px;
  border-color: rgba(255, 255, 255, 0.18);
  flex-shrink: 0;
}
.side-ring-outer {
  width: 45px;
  height: 45px;
  border-radius: 23px;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  background-color: rgba(255, 255, 255, 0.9);
}
.side-ring-inner {
  width: 33px;
  height: 33px;
  border-radius: 17px;
  background-color: #262626;
}
.side-pill {
  width: 70px;
  flex: 1;
  margin-top: 10px;
  border-radius: 35px;
  background-color: rgba(255, 255, 255, 0.15);
  border-width: 1px;
  border-color: rgba(255, 255, 255, 0.18);
}
.desktop-text {
  font-family: "MiSans", "Mi Sans", sans-serif;
}

/* ================= 竖屏 MIUI 深色风格（E7 Pro 480×640） =================
   只用本仓库已在真机验证过的样式子集：纯色 + rgba 叠加、显式 flex、大圆角、
   absolute 定位。X5 分支未使用以下任何类，横屏表现不变。 */
.p-root {
  width: 480px;
  height: 640px;
  position: relative;
  flex-direction: column;
  background-color: #0b0b0f;
  border-radius: 0px;
  overflow: hidden;
  flex-shrink: 0;
}
.p-wallpaper-clip {
  position: absolute;
  left: 0;
  top: 0;
  width: 480px;
  height: 640px;
  border-radius: 0px;
  overflow: hidden;
  background-color: #000000;
}
.p-wallpaper-image {
  position: absolute;
  left: 0;
  top: 0;
  width: 480px;
  height: 640px;
}
/* 压暗层：壁纸上叠纯黑半透明，保证白字对比度（无渐变可用） */
.p-scrim {
  position: absolute;
  left: 0;
  top: 0;
  width: 480px;
  height: 640px;
  background-color: rgba(6, 6, 10, 0.62);
}
.p-status {
  position: relative;
  width: 480px;
  height: 30px;
  padding: 0 20px;
  flex-direction: row;
  align-items: center;
  justify-content: space-between;
  flex-shrink: 0;
}
.p-status-app {
  color: rgba(255, 255, 255, 0.72);
  font-size: 13px;
  font-weight: bold;
}
.p-status-time {
  color: rgba(255, 255, 255, 0.72);
  font-size: 13px;
}
/* 主时钟：MIUI 特征性超大字号 + 紧行高 */
.p-hero {
  position: relative;
  width: 480px;
  height: 128px;
  padding: 0 24px;
  flex-direction: column;
  flex-shrink: 0;
}
.p-hero-time {
  color: #FFFFFF;
  font-size: 82px;
  font-weight: bold;
  line-height: 86px;
}
.p-hero-sub {
  margin-top: 4px;
  height: 24px;
  flex-direction: row;
  align-items: center;
}
.p-hero-date {
  color: rgba(255, 255, 255, 0.86);
  font-size: 17px;
}
.p-hero-dot {
  margin: 0 8px;
  color: rgba(255, 255, 255, 0.45);
  font-size: 17px;
}
.p-hero-greet {
  color: rgba(255, 255, 255, 0.86);
  font-size: 17px;
}
/* 快捷磁贴：4 列，圆角方形容器 + 浅色图标 */
.p-tiles {
  position: relative;
  width: 480px;
  height: 104px;
  padding: 0 18px;
  flex-direction: row;
  justify-content: space-between;
  flex-shrink: 0;
}
.p-tile {
  width: 82px;
  height: 104px;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  border-radius: 16px;
  background-color: rgba(255, 255, 255, 0.09);
  border-width: 1px;
  border-color: rgba(255, 255, 255, 0.07);
}
.p-tile-icon {
  width: 34px;
  height: 34px;
  object-fit: contain;
}
.p-tile-label {
  margin-top: 9px;
  color: rgba(255, 255, 255, 0.92);
  font-size: 14px;
}
.p-section-head {
  position: relative;
  width: 480px;
  height: 34px;
  margin-top: 16px;
  padding: 0 22px;
  flex-direction: row;
  align-items: center;
  justify-content: space-between;
  flex-shrink: 0;
}
.p-section-title {
  color: #FFFFFF;
  font-size: 19px;
  font-weight: bold;
}
.p-section-btn {
  min-width: 62px;
  height: 30px;
  padding: 0 14px;
  align-items: center;
  justify-content: center;
  border-radius: 12px;
  background-color: rgba(255, 255, 255, 0.14);
}
.p-section-btn-text {
  color: #FFFFFF;
  font-size: 14px;
}
.p-grid-scroll {
  width: 480px;
  height: 0;
  flex: 1;
  padding: 0 18px;
  flex-direction: column;
}
.p-grid {
  width: 444px;
  flex-direction: column;
}
.p-grid-row {
  width: 444px;
  height: 96px;
  margin-bottom: 10px;
  flex-direction: row;
  justify-content: space-between;
}
.p-app {
  width: 102px;
  height: 96px;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  border-radius: 16px;
  background-color: rgba(255, 255, 255, 0.06);
}
.p-app-box {
  width: 46px;
  height: 46px;
  align-items: center;
  justify-content: center;
  border-radius: 12px;
  background-color: rgba(255, 255, 255, 0.10);
}
.p-app-icon {
  width: 30px;
  height: 30px;
  object-fit: contain;
}
.p-app-name {
  margin-top: 8px;
  width: 92px;
  color: rgba(255, 255, 255, 0.88);
  font-size: 13px;
  text-align: center;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}
.p-empty {
  margin-top: 20px;
  color: rgba(255, 255, 255, 0.6);
  font-size: 15px;
  text-align: center;
}
/* Dock：底部通栏胶囊 */
.p-dock {
  position: relative;
  width: 480px;
  height: 84px;
  padding: 0 18px;
  flex-direction: row;
  align-items: center;
  justify-content: space-between;
  flex-shrink: 0;
}
.p-dock-item {
  width: 100px;
  height: 58px;
  align-items: center;
  justify-content: center;
  border-radius: 16px;
  background-color: rgba(255, 255, 255, 0.10);
}
.p-dock-main {
  background-color: #2655ff;
}
.p-dock-icon {
  width: 28px;
  height: 28px;
  object-fit: contain;
}
.p-toast {
  position: absolute;
  left: 40px;
  top: 552px;
  width: 400px;
  padding: 10px 16px;
  align-items: center;
  justify-content: center;
  border-radius: 20px;
  background-color: rgba(0, 0, 0, 0.82);
}
.p-toast-text {
  color: #FFFFFF;
  font-size: 14px;
  text-align: center;
}
</style>
