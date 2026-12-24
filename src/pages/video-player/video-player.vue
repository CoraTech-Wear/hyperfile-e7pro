<template>
  <div :class="videoLayoutClass">
    <div class="video-portrait-header" v-if="isPortrait">
      <div class="rail-button back-button video-portrait-back-button" @click="goBack">
        <image class="material-icon" src="/assets/icons/arrow_back.png" />
      </div>
      <text class="video-portrait-title">{{ fileName || '视频' }}</text>
      <text class="video-portrait-time">{{ timeText }}</text>
    </div>
    <div class="video-layout-back" v-if="!isPortrait"><div class="video-layout-back-content">
      <div class="rail-button back-button" @click="goBack">
        <image class="material-icon" src="/assets/icons/arrow_back.png" />
      </div>
    </div></div>
    <div class="video-layout-left" v-if="!isPortrait"><scroller class="video-layout-left-scroll" scroll-direction="vertical" show-scrollbar="false"><div class="video-layout-left-content"><div class="video-layout-left-items">
      <div class="rail-button rail-button-accent" @click="togglePlayback">
        <text class="video-rail-label">{{ playing ? '暂停' : '播放' }}</text>
      </div>
      <text class="rail-progress">{{ fileName || '视频' }}</text>
      <text class="rail-progress">{{ timeText }}</text>
    </div></div></scroller></div>
    <div :class="videoCenterClass">
    <div class="center-content video-center">
      <text v-if="!started && !error" class="video-message">正在初始化播放器…</text>
      <text v-else-if="error" class="video-message">{{ error }}</text>
    </div>
    </div>
    <div class="video-layout-right" v-if="!isPortrait"><scroller class="video-layout-right-scroll" scroll-direction="vertical" show-scrollbar="false"><div class="video-layout-right-content">
      <div class="rail-button" @click="seekBy(-10000)">
        <text class="video-rail-label">-10s</text>
      </div>
      <div class="rail-button" @click="seekBy(10000)">
        <text class="video-rail-label">+10s</text>
      </div>
      <div class="rail-button" @click="toggleSettings">
        <image class="material-icon" src="/assets/icons/settings.png" />
      </div>
    </div></scroller></div>
    <div class="video-portrait-controls" v-if="isPortrait">
      <div class="rail-button video-portrait-control" @click="seekBy(-10000)">
        <text class="video-rail-label">-10s</text>
      </div>
      <div class="rail-button rail-button-accent video-portrait-control" @click="togglePlayback">
        <text class="video-rail-label">{{ playing ? '暂停' : '播放' }}</text>
      </div>
      <div class="rail-button video-portrait-control" @click="seekBy(10000)">
        <text class="video-rail-label">+10s</text>
      </div>
      <div class="rail-button video-portrait-control" @click="toggleSettings">
        <image class="material-icon" src="/assets/icons/settings.png" />
      </div>
    </div>
    <div class="video-layout-dialog-host">
      <div class="reader-panel-mask page-frame-dialog-mask" v-if="settingsVisible" @click="closeSettings">
        <div :class="videoSettingsCardClass" @click.stop>
          <div class="reader-panel-header" :style="{flexDirection: 'row'}">
            <text class="reader-panel-title">播放设置</text>
            <div class="reader-panel-close" @click="closeSettings">
              <image class="material-icon" src="/assets/icons/close.png" />
            </div>
          </div>
          <text class="reader-setting-label">画面比例</text>
          <div class="segment video-aspect-options">
            <div :class="aspectMode === 'stretch' ? 'segment-item-active' : 'segment-item'" @click="changeAspectMode('stretch')">
              <text :class="aspectMode === 'stretch' ? 'segment-text-active' : 'segment-text'">拉伸填满</text>
            </div>
            <div :class="aspectMode === 'contain' ? 'segment-item-active' : 'segment-item'" @click="changeAspectMode('contain')">
              <text :class="aspectMode === 'contain' ? 'segment-text-active' : 'segment-text'">保持原比例</text>
            </div>
          </div>
          <text class="dialog-description">保持原比例时，画面可能出现黑边；拉伸填满会铺满播放区域。</text>
          <div class="setting-divider"></div>
          <text class="reader-setting-label">输出帧率</text>
          <div class="segment video-aspect-options">
            <div v-for="fps in [12, 18, 24]" :key="fps" :class="outputFps === fps ? 'segment-item-active' : 'segment-item'" @click="changeOutputFps(fps)">
              <text :class="outputFps === fps ? 'segment-text-active' : 'segment-text'">{{ fps }} FPS</text>
            </div>
          </div>
          <text class="dialog-description">降低输出帧率会减少缩放、传输和显示次数，但不会减少源视频的全部解码工作。</text>
          <div class="setting-divider"></div>
          <text class="reader-setting-label">音频输出</text>
          <div class="segment video-aspect-options">
            <div :class="audioEnabled ? 'segment-item-active' : 'segment-item'" @click="changeAudioEnabled(true)">
              <text :class="audioEnabled ? 'segment-text-active' : 'segment-text'">开启</text>
            </div>
            <div :class="!audioEnabled ? 'segment-item-active' : 'segment-item'" @click="changeAudioEnabled(false)">
              <text :class="!audioEnabled ? 'segment-text-active' : 'segment-text'">关闭（排查卡顿）</text>
            </div>
          </div>
          <text class="dialog-description">关闭音频后会重新启动播放器，可用于判断卡顿是否与音频输出链路有关。</text>
        </div>
      </div>
    </div>
  </div>
</template>

<script>

// 画面矩形必须按**实际 framebuffer 几何**推导，不能写死：
// X5 的逻辑 UI 为 800×254，但 /dev/fb0 是 254×800 竖向坐标，需要顺时针转置；
// E7 Pro 的 /dev/fb0 是 480×640 原生竖向、rotate=0，JS 直接给 fb 坐标、transpose=0。
// native 的 info() 会回报 fbVirtualWidth/Height 与 fbBpp，据此分支即可，页面上不留机型名判断。
const VIDEO_FB_RECT_LANDSCAPE = { transpose: 1, x: 12, y: 76, width: 230, height: 656 }

function resolveVideoRect(info) {
  if (!info || info.ok !== true) return VIDEO_FB_RECT_LANDSCAPE
  const w = Number(info.fbVirtualWidth) || 0
  const h = Number(info.fbVirtualHeight) || 0
  const bpp = Number(info.fbBpp) || 0
  // X5 也使用竖向 framebuffer 坐标，但为 32bpp 并需要转置；E7 Pro 是原生竖屏 16bpp。
  if (w > 0 && h > w && bpp === 16) {
    const vh = Math.min(Math.round((w * 9) / 16), h - 120)
    return { transpose: 0, x: 0, y: Math.round((h - vh) / 2), width: w, height: vh }
  }
  return VIDEO_FB_RECT_LANDSCAPE
}

export default {
  name: 'video-player',
  data() {
    return {
      filePath: '',
      fileName: '',
      player: null,
      started: false,
      playing: false,
      positionMs: 0,
      durationMs: 0,
      state: 'idle',
      error: '',
      pollTimer: null,
      closing: false,
      aspectMode: 'contain',
      outputFps: 24,
      fbRect: VIDEO_FB_RECT_LANDSCAPE,
      audioEnabled: true,
      settingsVisible: false
    }
  },
  computed: {
    isPortrait() {
      const layout = globalThis.$deviceProfile && globalThis.$deviceProfile.layout
      return Boolean(layout) && layout.logicalHeight > layout.logicalWidth
    },
    videoLayoutClass() {
      return this.isPortrait
        ? 'video-player-page video-layout video-layout-portrait'
        : 'video-player-page video-layout'
    },
    videoCenterClass() {
      return this.isPortrait
        ? 'video-layout-center video-layout-center-portrait'
        : 'video-layout-center'
    },
    videoSettingsCardClass() {
      return this.isPortrait ? 'reader-panel video-settings-card-portrait' : 'reader-panel'
    },
    progressPercent() {
      if (this.durationMs <= 0) return '0%'
      return Math.max(0, Math.min(100, this.positionMs / this.durationMs * 100)) + '%'
    },
    timeText() {
      return this.formatTime(this.positionMs) + ' / '
        + (this.durationMs > 0 ? this.formatTime(this.durationMs) : '--:--')
    },
    statusText() {
      if (this.error) return '播放失败'
      if (!this.started) return '初始化中'
      if (this.state === 'paused') return '已暂停'
      if (this.state === 'ended') return '播放结束'
      if (this.state === 'error') return '播放出错'
      return '正在播放'
    }
  },
  methods: {
    onLoad(options) {
      this.startPlayback(options)
    },
    onShow() {
      if (!this.filePath) this.startPlayback()
    },
    onUnload() {
      this.closing = true
      if (this.pollTimer) {
        clearInterval(this.pollTimer)
        this.pollTimer = null
      }
      this.releasePlayer()
    },
    async startPlayback(options) {
      if (this.started || this.player) return
      const target = options || (this.$page && this.$page.options) || {}
      if (!target.path) {
        this.error = '没有收到视频文件路径'
        return
      }
      this.filePath = String(target.path)
      this.fileName = String(target.name || target.path)
      try {
        const module = await import('player')
        if (this.closing) return
        this.player = module.default || module
        if (!this.player || typeof this.player.open !== 'function') {
          throw new Error('原生播放器模块未提供 open()')
        }
        this.applyDeviceGeometry()
        this.openPlayer(0)
      } catch (e) {
        this.error = e && e.message ? e.message : String(e)
        this.state = 'error'
      }
    },
    applyDeviceGeometry() {
      // info() 失败不致命：退回 X5 那套转置矩形，老机型行为不变。
      try {
        if (typeof this.player.info !== 'function') return
        const info = this.player.info()
        this.fbRect = resolveVideoRect(info)
        // 单核 Cortex-A7 上没有多核余量，24fps 的送屏节拍会把解码线程压成持续满载；
        // 竖向 16bpp 机型先按 18fps 起步（预转码约定 15–20fps），真机再调。
        const vertical = this.fbRect.transpose === 0
        if (vertical && this.outputFps > 18) this.outputFps = 18
      } catch (e) {
        this.fbRect = VIDEO_FB_RECT_LANDSCAPE
      }
    },
    openPlayer(startMs) {
      // 15th native argument selects stretch (1) or preserve-aspect (0).
      const rect = this.fbRect || VIDEO_FB_RECT_LANDSCAPE
      const result = this.player.open(
        this.filePath, startMs || 0, this.durationMs || 0, this.outputFps, this.audioEnabled ? 1 : 0,
        rect.transpose, rect.x, rect.y, rect.width, rect.height,
        null, null, null, null, this.aspectMode === 'stretch' ? 1 : 0
      )
      if (!result || result.ok !== true) {
        throw new Error(result && result.error ? result.error : '原生播放器启动失败')
      }
      this.started = true
      this.playing = true
      this.state = result.state || 'playing'
      this.positionMs = Number(result.positionMs) || startMs || 0
      this.durationMs = Number(result.durationMs) || this.durationMs || 0
      if (this.pollTimer) clearInterval(this.pollTimer)
      this.pollTimer = setInterval(this.refreshStatus, 500)
      this.refreshStatus()
    },
    toggleSettings() {
      if (this.settingsVisible) {
        this.closeSettings()
        return
      }
      this.settingsVisible = true
    },
    closeSettings() {
      this.settingsVisible = false
    },
    changeAspectMode(mode) {
      if (mode !== 'stretch' && mode !== 'contain') return
      if (this.aspectMode === mode) return
      this.aspectMode = mode
      this.applyPlaybackSettings()
    },
    changeOutputFps(fps) {
      const value = Number(fps)
      if ([12, 18, 24].indexOf(value) < 0 || this.outputFps === value) return
      this.outputFps = value
      this.applyPlaybackSettings()
    },
    changeAudioEnabled(enabled) {
      const value = !!enabled
      if (this.audioEnabled === value) return
      this.audioEnabled = value
      this.applyPlaybackSettings()
    },
    applyPlaybackSettings() {
      this.closeSettings()
      if (!this.player || !this.started) return
      const resumePlayback = this.playing
      const position = this.positionMs
      try {
        this.player.stop()
        this.started = false
        this.error = ''
        this.openPlayer(position)
        if (!resumePlayback) {
          this.player.pause()
          this.playing = false
          this.state = 'paused'
        }
      } catch (e) {
        this.error = e && e.message ? e.message : String(e)
        this.state = 'error'
      }
    },
    refreshStatus() {
      if (!this.player || this.closing) return
      try {
        const status = this.player.status()
        if (!status) return
        this.state = status.state || this.state
        this.playing = this.state === 'playing'
        this.positionMs = Math.max(0, Number(status.positionMs) || this.positionMs)
        this.durationMs = Math.max(0, Number(status.durationMs) || this.durationMs)
        if (this.state === 'error' && status.error) this.error = status.error
      } catch (e) {
        this.error = e && e.message ? e.message : String(e)
        this.state = 'error'
      }
    },
    togglePlayback() {
      if (!this.player || !this.started) return
      try {
        const result = this.playing ? this.player.pause() : this.player.resume()
        if (result && result.ok === false) throw new Error(result.error || '播放控制失败')
        this.playing = !this.playing
        this.state = this.playing ? 'playing' : 'paused'
      } catch (e) {
        this.error = e && e.message ? e.message : String(e)
      }
    },
    seekBy(delta) {
      if (!this.player || !this.started) return
      try {
        const target = Math.max(0, this.positionMs + delta)
        const result = this.player.seek(target)
        if (result && result.ok === false) throw new Error(result.error || '定位失败')
        this.positionMs = Number(result.positionMs) || target
        this.state = result.state || this.state
        this.playing = this.state === 'playing'
        this.error = ''
      } catch (e) {
        this.error = e && e.message ? e.message : String(e)
      }
    },
    releasePlayer() {
      if (!this.player) return
      try {
        this.player.release()
      } catch (e) {
        // 页面卸载时只做尽力清理，不再更新已销毁页面状态。
      }
      this.player = null
    },
    goBack() {
      this.releasePlayer()
      this.$page.finish()
    },
    formatTime(value) {
      const total = Math.floor(Math.max(0, Number(value) || 0) / 1000)
      const hours = Math.floor(total / 3600)
      const minutes = Math.floor((total % 3600) / 60)
      const seconds = total % 60
      const mm = (hours > 0 ? String(minutes).padStart(2, '0') : String(minutes))
      const ss = String(seconds).padStart(2, '0')
      return (hours > 0 ? hours + ':' : '') + mm + ':' + ss
    }
  }
}
</script>

<style lang="less">

.video-layout { width:100%; height:100%; position:relative; flex-direction:row; }
.video-layout-back { position:absolute; left:0; top:8px; width:68px; height:52px; align-items:center; justify-content:center; z-index:20; }
.video-layout-back-content { width:68px; height:52px; flex-direction:row; align-items:center; justify-content:center; }
.video-layout-left { width:68px; height:100%; flex-shrink:0; flex-direction:column; padding-top:64px; }
.video-layout-left-scroll { width:68px; height:0; flex:1; }
.video-layout-left-content { width:68px; min-height:100%; flex-direction:column; align-items:center; justify-content:center; }
.video-layout-left-items { width:52px; align-self:center; flex-direction:column; align-items:center; justify-content:center; }
.video-layout-center { width:0; min-width:0; height:100%; flex:1; flex-direction:column; }
.video-layout-right { width:76px; height:100%; flex-shrink:0; flex-direction:column; }
.video-layout-right-scroll { width:76px; height:0; flex:1; }
.video-layout-right-content { width:76px; min-height:100%; flex-direction:column; align-items:center; justify-content:center; }
.video-layout-dialog-host { position:absolute; left:0; right:0; top:0; bottom:0; z-index:40; }
.video-layout-portrait { flex-direction:column; }
 .video-portrait-header { width:100%; height:56px; flex-shrink:0; flex-direction:row; align-items:center; padding:4px 12px; }
  .video-portrait-back-button { width:40px; height:40px; margin:0; border-radius:16px; }
.video-portrait-title { flex:1; min-width:0; margin-left:8px; color:#ffffff; font-size:14px; text-overflow:ellipsis; }
.video-portrait-time { margin-left:6px; color:#c8c8cf; font-size:11px; }
.video-layout-center-portrait { width:100%; height:0; min-width:0; flex:1; }
 .video-portrait-controls { width:100%; height:64px; flex-shrink:0; flex-direction:row; align-items:center; justify-content:space-around; padding:0 12px; }
  .video-portrait-control { width:40px; height:40px; margin:0; border-radius:16px; }

@import '../../styles/material.less';

.video-center {
  align-items: center;
  justify-content: center;
  background-color: #000000;
}

.video-message {
  color: #ffffff;
  font-size: 13px;
  max-width: 580px;
  max-height: 48px;
  text-align: center;
}

.video-rail-label {
  color: @on-surface;
  font-size: 13px;
  font-weight: bold;
  text-align: center;
}

.video-settings-card {
  width: 420px;
}
.video-settings-card-portrait { width: 340px; }

.video-setting-label {
  color: @on-surface;
  font-size: 16px;
  font-weight: bold;
  margin-top: 8px;
}

.video-aspect-options {
  width: 100%;
  margin-top: 10px;
  margin-bottom: 10px;
  justify-content: space-around;
}
</style>
