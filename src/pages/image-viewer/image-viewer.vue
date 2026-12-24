<template>
  <div class="reader-page" :style="{flexDirection: 'row'}">
    <div class="left-rail">
      <div class="rail-button back-button" @click="goBack">
        <image class="material-icon" src="/assets/icons/arrow_back.png" />
      </div>
      <text class="rail-progress image-name">{{ fileName || '图片查看' }}</text>
      <text class="rail-progress image-zoom-label">{{ Math.round(zoom * 100) }}%</text>
    </div>

    <div class="center-content">
      <div v-if="loading" class="viewer-message">
        <text>正在读取图片…</text>
      </div>
      <div v-else-if="error" class="viewer-message image-error">
        <text class="image-error-title">无法打开图片</text>
        <text class="image-error-message">{{ error }}</text>
      </div>
      <scroller v-else class="reader-scroll-area image-scroll-area" :style="imageAreaStyle" scroll-direction="horizontal" show-scrollbar="false">
        <image
          class="image-content"
          :src="imageSource"
          :style="{width: imageWidth}"
          @load="onImageLoad"
          @error="onImageError"
        />
      </scroller>
    </div>

    <div class="right-rail">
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
import { textGeometry } from '../../compat/device-profile.js'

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
      imageSourceMode: 'uri'
    }
  },
  computed: {
    imageAreaStyle() {
      const geometry = textGeometry(globalThis.$deviceProfile)
      return {
        width: geometry.width + 'px',
        height: geometry.height + 'px'
      }
    },
    imageWidth() {
      return Math.round(textGeometry(globalThis.$deviceProfile).width * this.zoom) + 'px'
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
      this.fileName = String(target.name || target.path)
      this.imageSource = ''
      this.imageSourceMode = 'uri'
      this.error = ''
      this.zoom = 1
      this.loading = true
      try {
        const stat = await fs.stat(path)
        if (generation !== this.loadGeneration) return
        if (isDirectory(stat)) throw new Error('目标路径是文件夹')
        // Falcon builds differ: some image loaders accept file:// URIs, while
        // others require the absolute filesystem path. Try both at runtime.
        this.imageSource = path.startsWith('file://') ? path : 'file://' + path
      } catch (e) {
        if (generation === this.loadGeneration) {
          this.error = e && e.message ? e.message : String(e)
        }
      } finally {
        if (generation === this.loadGeneration) this.loading = false
      }
    },
    onImageLoad() {
      this.error = ''
    },
    onImageError() {
      if (this.imageSourceMode === 'uri') {
        this.imageSourceMode = 'path'
        this.imageSource = this.filePath
        return
      }
      this.error = '图片组件无法读取此文件。路径：' + this.filePath
    },
    changeZoom(delta) {
      const next = Math.max(0.5, Math.min(3, this.zoom + delta))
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

.image-name { width: 60px; max-height: 72px; overflow: hidden; text-overflow: ellipsis; }
.image-zoom-label { color: @primary; font-weight: bold; }
.image-content { display: block; }
.image-error { align-items: center; justify-content: center; }
.image-error-title { color: @error; font-size: 18px; font-weight: bold; }
.image-error-message { color: @on-surface-variant; font-size: 14px; margin-top: 8px; text-align: center; }
.image-reset-label { color: @on-primary-container; font-size: 13px; font-weight: bold; }
</style>
