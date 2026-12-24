<template>
  <div :class="isPortrait ? 'reader-page image-viewer-page image-viewer-portrait' : 'reader-page image-viewer-page'" :style="{flexDirection: isPortrait ? 'column' : 'row'}">
    <div v-if="isPortrait" class="image-viewer-topbar">
      <div class="rail-button image-viewer-control" @click="goBack">
        <image class="material-icon" src="/assets/icons/arrow_back.png" />
      </div>
      <text class="image-viewer-title">{{ fileName || '图片查看' }}</text>
      <text class="image-viewer-zoom">{{ Math.round(zoom * 100) }}%</text>
    </div>
    <div v-else class="left-rail">
      <div class="rail-button back-button" @click="goBack">
        <image class="material-icon" src="/assets/icons/arrow_back.png" />
      </div>
      <text class="rail-progress image-name">{{ fileName || '图片查看' }}</text>
      <text class="rail-progress image-zoom-label">{{ Math.round(zoom * 100) }}%</text>
    </div>

    <div class="center-content image-viewer-center" :style="isPortrait ? {width:'100%',height:'0px',flex:1,minHeight:0,padding:'0px'} : {width:'0px',flex:1,minWidth:0,padding:'12px'}">
      <div v-if="loading" class="viewer-message">
        <text>正在读取图片…</text>
      </div>
      <div v-else-if="error" class="viewer-message image-error">
        <text class="image-error-title">无法打开图片</text>
        <text class="image-error-message">{{ error }}</text>
      </div>
      <scroller v-else class="image-vertical-scroll" :style="imageScrollStyle" scroll-direction="vertical" show-scrollbar="false">
        <scroller class="image-horizontal-scroll" :style="imageHorizontalStyle" scroll-direction="horizontal" show-scrollbar="false">
          <image
            class="image-content"
            :src="imageSource"
            :style="imageDisplayStyle"
            @load="onImageLoad"
            @error="onImageError"
          />
        </scroller>
      </scroller>
    </div>

    <div v-if="isPortrait" class="image-viewer-bottom">
      <div class="rail-button image-viewer-control" @click="changeZoom(-0.25)">
        <image class="material-icon" src="/assets/icons/remove.png" />
      </div>
      <div class="rail-button rail-button-accent image-viewer-control" @click="resetZoom">
        <text class="image-reset-label">适配</text>
      </div>
      <div class="rail-button image-viewer-control" @click="changeZoom(0.25)">
        <image class="material-icon" src="/assets/icons/add.png" />
      </div>
    </div>
    <div v-else class="right-rail">
      <div class="rail-button" @click="changeZoom(-0.25)">
        <image class="material-icon" src="/assets/icons/remove.png" />
      </div>
      <div class="rail-button rail-button-accent" @click="resetZoom">
        <text class="image-reset-label">适配</text>
      </div>
      <div class="rail-button" @click="changeZoom(0.25)">
        <image class="material-icon" src="/assets/icons/add.png" />
      </div>
    </div>
  </div>
</template>

<script>
import { fs } from '../../utils/FileSystem/FileSystem.js'

function isDirectory(stat) {
  if (!stat) return false
  if (typeof stat.isDirectory === 'function') return stat.isDirectory()
  return stat.isDirectory === true
}

export default {
  name: 'image-viewer',
  data() {
    return {
      filePath: '',
      fileName: '',
      imageSource: '',
      zoom: 1,
      error: '',
      loading: false,
      loadGeneration: 0,
      imageSourceMode: 'path',
      imageNaturalWidth: 0,
      imageNaturalHeight: 0
    }
  },
  computed: {
    isPortrait() {
      const layout = globalThis.$deviceProfile && globalThis.$deviceProfile.layout
      return Boolean(layout) && layout.logicalHeight > layout.logicalWidth
    },
    viewportWidth() {
      const layout = globalThis.$deviceProfile && globalThis.$deviceProfile.layout
      return Math.max(160, (layout ? layout.logicalWidth : 800) - (this.isPortrait ? 24 : 32))
    },
    viewportHeight() {
      const layout = globalThis.$deviceProfile && globalThis.$deviceProfile.layout
      return Math.max(120, (layout ? layout.logicalHeight : 254) - (this.isPortrait ? 120 : 24))
    },
    fitScale() {
      if (!this.imageNaturalWidth || !this.imageNaturalHeight) return 1
      return Math.min(this.viewportWidth / this.imageNaturalWidth, this.viewportHeight / this.imageNaturalHeight)
    },
    imageDisplayWidth() {
      return Math.max(1, Math.round((this.imageNaturalWidth || this.viewportWidth) * this.fitScale * this.zoom))
    },
    imageDisplayHeight() {
      return Math.max(1, Math.round((this.imageNaturalHeight || this.viewportHeight) * this.fitScale * this.zoom))
    },
    imageScrollStyle() {
      return { width: '100%', height: '0px', flex: 1, minHeight: 0 }
    },
    imageHorizontalStyle() {
      return { width: this.imageDisplayWidth + 'px', height: this.imageDisplayHeight + 'px' }
    },
    imageDisplayStyle() {
      return { width: this.imageDisplayWidth + 'px', height: this.imageDisplayHeight + 'px' }
    }
  },
  methods: {
    onLoad(options) {
      this.loadTarget(options)
    },
    onShow() {
      if (!this.filePath) this.loadTarget()
    },
    onNewOptions(options) {
      this.loadTarget(options)
    },
    onUnload() {
      this.loadGeneration++
    },
    async loadTarget(options) {
      const target = options || (this.$page && this.$page.options) || {}
      if (!target.path) {
        this.error = '文件路径无效'
        return
      }
      const generation = ++this.loadGeneration
      const path = String(target.path)
      this.filePath = path
      this.fileName = String(target.name || path.split('/').pop() || path)
      this.imageSource = ''
      this.imageSourceMode = 'path'
      this.imageNaturalWidth = 0
      this.imageNaturalHeight = 0
      this.error = ''
      this.zoom = 1
      this.loading = true
      try {
        const stat = await fs.stat(path)
        if (generation !== this.loadGeneration) return
        if (isDirectory(stat)) throw new Error('目标路径是文件夹')
        // Falcon 的本地 image loader 通常直接接收绝对路径；失败后再尝试 file:// URI。
        this.imageSource = path
      } catch (e) {
        if (generation === this.loadGeneration) {
          this.error = e && e.message ? e.message : String(e)
        }
      } finally {
        if (generation === this.loadGeneration) this.loading = false
      }
    },
    onImageLoad(event) {
      const detail = event && event.detail ? event.detail : event
      const size = (event && event.size) || (detail && detail.size) || detail || {}
      const width = Number(size.naturalWidth || size.width || (detail && detail.width) || 0)
      const height = Number(size.naturalHeight || size.height || (detail && detail.height) || 0)
      if (width > 0 && height > 0) {
        this.imageNaturalWidth = width
        this.imageNaturalHeight = height
      }
      this.error = ''
    },
    onImageError() {
      if (this.imageSourceMode === 'path') {
        this.imageSourceMode = 'uri'
        this.imageSource = this.filePath.startsWith('file://')
          ? this.filePath
          : 'file://' + encodeURI(this.filePath)
        return
      }
      this.error = 'Falcon 图片组件无法读取此文件：' + this.filePath
    },
    changeZoom(delta) {
      const next = Math.max(0.25, Math.min(4, this.zoom + delta))
      this.zoom = Math.round(next * 100) / 100
    },
    resetZoom() {
      this.zoom = 1
    },
    goBack() {
      this.$page.finish()
    }
  }
}
</script>

<style lang="less">
@import '../../styles/material.less';
.image-viewer-page { width:100%; height:100%; min-height:0; }
.image-viewer-topbar { width:100%; height:56px; min-height:56px; padding:0 12px; flex-direction:row; align-items:center; background-color:@surface; }
.image-viewer-title { flex:1; min-width:0; margin-left:10px; color:@on-surface; font-size:16px; font-weight:bold; text-overflow:ellipsis; }
.image-viewer-zoom { color:@primary; font-size:13px; margin-left:8px; }
.image-viewer-control { width:40px; height:40px; border-radius:16px; margin:0 5px; }
.image-viewer-center { min-height:0; }
.image-viewer-bottom { width:100%; height:64px; min-height:64px; flex-direction:row; align-items:center; justify-content:center; background-color:@surface; }
.image-vertical-scroll { width:100%; height:0; flex:1; min-height:0; }
.image-horizontal-scroll { flex-shrink:0; }
.image-content { display:block; object-fit:contain; }
.image-name { width:60px; max-height:72px; overflow:hidden; text-overflow:ellipsis; }
.image-zoom-label { color:@primary; font-weight:bold; }
.image-error { align-items:center; justify-content:center; }
.image-error-title { color:@error; font-size:18px; font-weight:bold; }
.image-error-message { color:@on-surface-variant; font-size:14px; margin-top:8px; text-align:center; }
.image-reset-label { color:@on-primary-container; font-size:13px; font-weight:bold; }
</style>
