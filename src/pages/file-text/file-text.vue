<template>
  <div class="reader-page" :style="{flexDirection: 'row'}">
    <div class="left-rail">
      <div class="rail-button back-button" @click="goBack">
        <image class="material-icon" src="/assets/icons/arrow_back.png" />
      </div>
      <text class="rail-progress viewer-file-name">{{ fileName || extension || '文本查看' }}</text>
    </div>

    <div class="center-content">
      <div v-if="loading" class="viewer-message">
        <text>正在读取文件分块…</text>
      </div>
      <div v-else-if="error" class="viewer-message viewer-error">
        <text class="viewer-message-title">无法查看文件</text>
        <text class="viewer-message-body">{{ error }}</text>
      </div>
      <div v-else-if="largeFilePrompt" class="viewer-message large-file-prompt">
        <text class="viewer-message-title">文件较大</text>
        <text class="viewer-message-body">文件大小 {{ formatBytes(fileSize) }}。文本查看器将使用原生分块读取，每次最多读取 128 KB，不会一次载入整个文件。</text>
        <div class="prompt-action" @click="startLargeFile(isLog ? 'latest' : 'first')">
          <text>{{ isLog ? '查看最新日志' : '从文件开头查看' }}</text>
        </div>
        <div class="prompt-action prompt-action-secondary" @click="startLargeFile('latest')">
          <text>从文件末尾查看</text>
        </div>
      </div>
      <div v-else class="file-text-content">
        <div v-if="warning" class="preview-warning">
          <text class="preview-warning-text">{{ warning }}</text>
        </div>
        <scroller
          v-if="binary"
          class="reader-scroll-area source-scroll"
          :style="sourceScrollStyle"
          scroll-direction="vertical"
          show-scrollbar="false"
        >
          <div class="hex-line" v-for="(line, index) in hexLines" :key="index">
            <text class="hex-line-text">{{ line }}</text>
          </div>
        </scroller>
        <scroller
          v-else-if="mode === 'tree' && structuredTree"
          class="reader-scroll-area tree-scroll"
          :style="sourceScrollStyle"
          scroll-direction="vertical"
          show-scrollbar="false"
        >
          <div
            :class="row.hasChildren ? 'toc-row viewer-tree-expandable' : 'toc-row'"
            v-for="row in treeRows"
            :key="row.id"
            :style="{paddingLeft: (12 + row.depth * 18) + 'px'}"
            @click="toggleNode(row.id)"
          >
            <text class="viewer-tree-toggle">{{ row.hasChildren ? (row.expanded ? '−' : '+') : '·' }}</text>
            <text class="toc-label">{{ row.name }}</text>
            <text class="tree-summary">{{ row.summary }}</text>
          </div>
          <text v-if="treeRows.length >= 1000" class="source-limit-note">结构节点较多，仅显示前 1000 项</text>
        </scroller>
        <scroller
          v-else
          class="reader-scroll-area source-scroll"
          :style="sourceScrollStyle"
          scroll-direction="vertical"
          show-scrollbar="false"
        >
          <div class="source-line" v-for="(line, index) in sourceRows" :key="index">
            <text class="source-line-number">{{ line.number }}</text>
            <text
              v-for="(token, tokenIndex) in line.tokens"
              :key="tokenIndex"
              :class="'source-token source-token-' + token.kind"
            >{{ token.displayText }}</text>
          </div>
          <text v-if="sourceRowsTruncated" class="source-limit-note">当前分块内容较长，已限制渲染行数；可继续翻页查看后续内容。</text>
        </scroller>
      </div>
    </div>

    <div class="right-rail">
      <div v-if="canGoPrevious" class="rail-button" @click="loadChunk('previous')">
        <text class="viewer-mode-label">上一段</text>
      </div>
      <div v-if="canGoNext" class="rail-button" @click="loadChunk('next')">
        <text class="viewer-mode-label">下一段</text>
      </div>
      <div v-if="isLog && !atLatest" class="rail-button" @click="loadChunk('latest')">
        <text class="viewer-mode-label">最新</text>
      </div>
      <div
        v-if="!binary && mode !== 'source'"
        class="rail-button"
        @click="mode = 'source'"
      >
        <text class="viewer-mode-label">原文</text>
      </div>
      <div
        v-if="structuredTree && !binary"
        :class="mode === 'tree' ? 'rail-button rail-button-accent' : 'rail-button'"
        @click="mode = 'tree'"
      >
        <text class="viewer-mode-label">结构</text>
      </div>
    </div>
  </div>
</template>

<script>
import { textGeometry } from '../../compat/device-profile.js'
import {
  decodeUtf8,
  flattenTree,
  isLikelyBinary,
  languageForExtension,
  makeHexPreview,
  makeSourceRows,
  normalizeFileBytes,
  parseJsonTree,
  parseXmlTree
} from '../../utils/FileViewer.js'

const CHUNK_SIZE = 128 * 1024
const LOG_CHUNK_SIZE = 8 * 1024
const LARGE_FILE_LIMIT = 512 * 1024
const STRUCTURED_FILE_LIMIT = 512 * 1024

export default {
  name: 'file-text',
  data() {
    return {
      filePath: '',
      fileName: '',
      extension: '',
      fileSize: 0,
      loading: false,
      error: '',
      warning: '',
      mode: 'source',
      content: '',
      binary: false,
      hexLines: [],
      structuredTree: null,
      treeError: '',
      expandedIds: [],
      sourceRows: [],
      sourceRowsTruncated: false,
      loadGeneration: 0,
      largeFilePrompt: false,
      isLog: false,
      chunkStart: 0,
      chunkEnd: 0,
      canGoPrevious: false,
      canGoNext: false,
      atLatest: true
    }
  },
  computed: {
    sourceScrollStyle() {
      const geometry = textGeometry(globalThis.$deviceProfile)
      return {
        width: geometry.width + 'px',
        height: Math.max(120, geometry.height - (this.warning ? 36 : 0)) + 'px'
      }
    },
    language() {
      return languageForExtension(this.extension)
    },
    treeRows() {
      return flattenTree(this.structuredTree, this.expandedIds)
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
    async getNativeOps() {
      const module = await import('hyperfile_local_ops')
      const api = module && (module.default || module)
      if (!api || typeof api.fileInfo !== 'function' || typeof api.readRange !== 'function') {
        throw new Error('当前安装包的 local ops 未提供分块读取接口，请重新构建并安装新版 AMR')
      }
      return api
    },
    async readBytes(api, offset, length) {
      const value = api.readRange(this.filePath, offset, length)
      return normalizeFileBytes(value && typeof value.then === 'function' ? await value : value)
    },
    async readWholeSmallFile(api, size) {
      const chunks = []
      for (let offset = 0; offset < size; offset += CHUNK_SIZE) {
        const bytes = await this.readBytes(api, offset, Math.min(CHUNK_SIZE, size - offset))
        for (let i = 0; i < bytes.length; i++) chunks.push(bytes[i])
      }
      return decodeUtf8(chunks).replace(/^\uFEFF/, '')
    },
    async loadTarget(options) {
      const target = options || (this.$page && this.$page.options) || {}
      if (!target.path) {
        this.error = '文件路径无效'
        return
      }
      if (this.filePath === target.path && (this.loading || this.content || this.binary || this.largeFilePrompt)) return
      const generation = ++this.loadGeneration
      this.filePath = String(target.path)
      this.fileName = String(target.name || target.path)
      this.extension = String(target.extension || '').toUpperCase()
      this.loading = true
      this.error = ''
      this.warning = ''
      this.content = ''
      this.binary = false
      this.hexLines = []
      this.sourceRows = []
      this.sourceRowsTruncated = false
      this.structuredTree = null
      this.treeError = ''
      this.expandedIds = []
      this.mode = 'source'
      this.largeFilePrompt = false
      this.chunkStart = 0
      this.chunkEnd = 0
      this.canGoPrevious = false
      this.canGoNext = false
      this.atLatest = true
      this.isLog = /\.log(?:\.\d+)?$/i.test(this.fileName) || /\.log(?:\.\d+)?$/i.test(this.filePath)
      try {
        const api = await this.getNativeOps()
        const info = api.fileInfo(this.filePath)
        const metadata = info && typeof info.then === 'function' ? await info : info
        if (generation !== this.loadGeneration) return
        this.fileSize = Math.max(0, Number(metadata && metadata.size) || 0)
        if (this.fileSize > LARGE_FILE_LIMIT) {
          this.largeFilePrompt = true
          return
        }
        await this.loadChunk(this.isLog ? 'latest' : 'first', api, generation)
      } catch (e) {
        if (generation === this.loadGeneration) this.error = e && e.message ? e.message : String(e)
      } finally {
        if (generation === this.loadGeneration) this.loading = false
      }
    },
    async startLargeFile(direction) {
      this.largeFilePrompt = false
      await this.loadChunk(direction)
    },
    async loadChunk(direction, providedApi, providedGeneration) {
      const generation = providedGeneration || ++this.loadGeneration
      this.loading = true
      this.error = ''
      this.warning = ''
      this.binary = false
      this.hexLines = []
      this.sourceRows = []
      this.sourceRowsTruncated = false
      this.mode = 'source'
      const pageSize = this.isLog ? LOG_CHUNK_SIZE : CHUNK_SIZE
      let offset = 0
      let length = pageSize
      let previousBoundary = null
      if (direction === 'latest') {
        offset = Math.max(0, this.fileSize - pageSize)
      } else if (direction === 'next') {
        offset = this.chunkEnd
      } else if (direction === 'previous') {
        offset = Math.max(0, this.chunkStart - pageSize)
        previousBoundary = this.chunkStart
      }
      length = Math.min(pageSize, Math.max(0, this.fileSize - offset))
      try {
        const api = providedApi || await this.getNativeOps()
        let bytes = await this.readBytes(api, offset, length)
        if (generation !== this.loadGeneration) return
        let actualEnd = offset + bytes.length
        let skip = 0
        if (offset > 0) {
          while (skip < bytes.length && bytes[skip] !== 10) skip++
          if (skip < bytes.length) skip++
        }
        if (direction === 'previous' && previousBoundary !== null) {
          const absoluteEnd = offset + bytes.length
          if (absoluteEnd > previousBoundary) {
            const allowed = previousBoundary - offset
            let cut = Math.max(0, Math.min(bytes.length, allowed))
            while (cut > 0 && bytes[cut - 1] !== 10) cut--
            bytes = bytes.slice(0, cut)
            actualEnd = offset + cut
          }
        }
        if (skip >= bytes.length && bytes.length > 0) skip = 0
        bytes = bytes.slice(skip)
        this.chunkStart = offset + skip
        // The native API clamps reads at EOF; the requested range is bounded by fileSize.
        this.chunkEnd = Math.min(this.fileSize, actualEnd)
        this.canGoPrevious = this.chunkStart > 0
        this.canGoNext = this.chunkEnd < this.fileSize
        this.atLatest = this.chunkEnd >= this.fileSize
        this.binary = isLikelyBinary(bytes)
        if (this.binary) {
          this.hexLines = makeHexPreview(bytes)
          this.warning = '检测到疑似二进制内容，当前分块以十六进制显示。'
        } else {
          let text = decodeUtf8(bytes).replace(this.chunkStart === 0 ? /^\uFEFF/ : /^$^/, '')
          if (this.isLog && direction === 'latest' && offset > 0) {
            const tailLines = text.split(/\r?\n/)
            if (tailLines.length > 10) {
              text = tailLines.slice(-10).join('\n')
              this.sourceRowsTruncated = true
            }
          }
          const lines = makeSourceRows(text, this.language)
          this.sourceRows = lines.rows
          this.sourceRowsTruncated = this.sourceRowsTruncated || lines.truncated
          if (this.fileSize > CHUNK_SIZE) {
            this.warning = '分段 ' + (this.chunkStart + 1) + '–' + this.chunkEnd + ' / ' + this.fileSize + ' 字节'
          }
          if (this.sourceRowsTruncated) this.warning += (this.warning ? '；' : '') + (this.isLog && direction === 'latest' && offset > 0 ? '已直接显示日志末尾 10 行，可用上一段查看更早内容' : '当前分块行数较多，已限制渲染数量')
          if (this.fileSize <= STRUCTURED_FILE_LIMIT
            && (this.language === 'json' || this.extension === 'JSONC' || this.language === 'xml')) {
            try {
              const wholeText = await this.readWholeSmallFile(api, this.fileSize)
              if (generation !== this.loadGeneration) return
              this.content = wholeText
              if (this.language === 'json' || this.extension === 'JSONC') {
                this.structuredTree = parseJsonTree(wholeText)
              } else {
                this.structuredTree = parseXmlTree(wholeText)
              }
              if (this.structuredTree) {
                this.mode = 'tree'
                this.expandedIds = [this.structuredTree[0].id]
              }
            } catch (e) {
              this.treeError = '结构解析失败，已保留原文语法高亮查看。'
              this.warning = (this.warning ? this.warning + '；' : '') + this.treeError
            }
          } else if (this.fileSize > STRUCTURED_FILE_LIMIT
            && (this.language === 'json' || this.extension === 'JSONC' || this.language === 'xml')) {
            this.treeError = '文件过大，结构视图暂不可用；原文语法高亮和分块浏览仍可使用。'
            this.warning = (this.warning ? this.warning + '；' : '') + this.treeError
          }
        }
        if (this.isLog && this.atLatest) this.warning = (this.warning ? this.warning + '；' : '') + '已定位到日志最新部分'
      } catch (e) {
        if (generation === this.loadGeneration) this.error = e && e.message ? e.message : String(e)
      } finally {
        if (generation === this.loadGeneration) this.loading = false
      }
    },
    formatBytes(value) {
      const size = Number(value) || 0
      if (size < 1024) return size + ' B'
      if (size < 1024 * 1024) return (size / 1024).toFixed(1) + ' KB'
      return (size / (1024 * 1024)).toFixed(2) + ' MB'
    },
    toggleNode(id) {
      const index = this.expandedIds.indexOf(id)
      const next = this.expandedIds.slice()
      if (index >= 0) next.splice(index, 1)
      else next.push(id)
      this.expandedIds = next
    },
    goBack() {
      this.$page.finish()
    }
  }
}
</script>

<style lang="less">
@import '../../styles/material.less';

.file-text-content { flex: 1; min-height: 0; flex-direction: column; }
.preview-warning { height: 30px; min-height: 30px; align-items: center; justify-content: center; margin-bottom: 6px; padding: 0 8px; border-radius: 12px; background-color: @secondary-container; }
.preview-warning-text { color: @on-secondary-container; font-size: 12px; text-align: center; }
.source-scroll { padding: 4px; background-color: @surface-container; }
.source-line { width: 100%; min-height: 22px; flex-direction: row; align-items: flex-start; }
.source-line-number { width: 38px; min-width: 38px; color: @on-surface-variant; font-size: 12px; line-height: 20px; text-align: right; padding-right: 8px; }
.source-token { color: @on-surface; font-size: 14px; line-height: 20px; font-family: monospace; }
.source-token-keyword { color: @primary; }
.source-token-string { color: @secondary; }
.source-token-comment { color: @on-surface-variant; }
.source-token-number { color: @tertiary; }
.source-token-tag { color: @primary; }
.source-token-attribute { color: @secondary; }
.source-token-punctuation { color: @tertiary; }
.hex-line { min-height: 24px; flex-direction: row; padding: 0 8px; }
.hex-line-text { color: @error; font-size: 14px; line-height: 22px; font-family: monospace; }
.tree-scroll { padding: 4px; }
.viewer-tree-expandable { background-color: @surface-container-high; }
.viewer-tree-toggle { width: 24px; min-width: 24px; color: @primary; font-size: 17px; text-align: center; }
.tree-summary { flex: 1; color: @on-surface-variant; font-size: 13px; margin-left: 8px; }
.source-limit-note { min-height: 30px; color: @on-surface-variant; font-size: 12px; }
.viewer-mode-label { color: @on-surface; font-size: 13px; font-weight: bold; }
.viewer-file-name { width: 60px; max-height: 72px; overflow: hidden; text-overflow: ellipsis; }
.viewer-message { flex: 1; flex-direction: column; align-items: center; justify-content: center; color: @on-surface-variant; font-size: 17px; text-align: center; }
.viewer-error { color: @error; }
.viewer-message-title { margin-bottom: 8px; color: @error; font-size: 18px; font-weight: bold; }
.viewer-message-body { color: @on-surface-variant; font-size: 14px; }
.large-file-prompt { padding: 12px; }
.prompt-action { min-width: 150px; height: 34px; margin-top: 8px; padding: 0 14px; align-items: center; justify-content: center; border-radius: 8px; background-color: @primary-container; color: @on-primary-container; font-size: 14px; }
.prompt-action-secondary { background-color: @surface-container-high; color: @on-surface; }
</style>
