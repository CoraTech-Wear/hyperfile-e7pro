<!--
  文本阅读器（readex-nt 阅读器移植版，纯 JS 分页，无原生依赖）
  - txt：分页浏览（左右翻页）+ 小说章节目录（自动生成，可跳转）
  - 书架书籍：加入时已预分页，按 chunk 懒加载，进度记忆到 shelf.json
  - 其他文本：保留滚动浏览；ad-hoc 阅读进度记 reader-history.json
  - 设置：字号 / 行距步进器（readex-nt 同款），改动后按比例保持阅读位置
  横屏沿用 readex-nt 左右工具轨；E7 Pro 竖屏使用顶部目录栏、底部翻页栏与全宽正文。
-->
<template>
  <div :class="readerLayoutClass">
    <div class="reader-layout-back" :style="isPortrait ? {left:'4px',top:'4px',width:'48px',height:'48px'} : {}"><div class="reader-layout-back-content" :style="isPortrait ? {width:'48px',height:'48px'} : {}">
      <div :class="isPortrait ? 'rail-button back-button reader-control-portrait' : 'rail-button back-button'" @click="goBack">
        <image class="material-icon" src="/assets/icons/arrow_back.png" />
      </div>
    </div></div>
    <div class="reader-layout-left" :style="isPortrait ? {width:'100%',height:'56px',flexShrink:0,paddingTop:'0px'} : {}"><scroller class="reader-layout-left-scroll" :style="isPortrait ? {width:'100%',height:'56px',flex:1} : {}" :scroll-direction="isPortrait ? 'horizontal' : 'vertical'" show-scrollbar="false"><div class="reader-layout-left-content" :style="isPortrait ? {width:'100%',minHeight:'56px',flexDirection:'row',alignItems:'center',justifyContent:'flex-start',paddingLeft:'56px'} : {}"><div class="reader-layout-left-items" :style="isPortrait ? {width:'100%',flexDirection:'row',alignItems:'center',justifyContent:'space-between',paddingRight:'12px'} : {}">
      <text v-if="isPortrait" class="reader-title-portrait">{{ readerTitle }}</text>
      <div :class="isPortrait ? 'rail-button rail-button-accent reader-control-portrait' : 'rail-button rail-button-accent'" v-if="mode === 'paged' && chapters.length > 0" @click="toggleToc">
        <image class="material-icon" src="/assets/icons/description.png" />
      </div>
      <text class="rail-progress" v-if="mode === 'paged'">{{ progressLabel }}</text>
    </div></div></scroller></div>
    <div class="reader-layout-center" :class="isPortrait ? 'reader-layout-center-portrait' : ''" :style="isPortrait ? {width:'100%',height:'0px',flex:1,minHeight:0,alignItems:'center'} : {}" @touchstart="onReaderTouchStart" @touchend="onReaderTouchEnd">
      <text v-if="mode === 'paged'" class="reader-page-text" :style="textStyle">{{ pageText }}</text>
      <scroller v-else class="reader-scroll-area" :style="readerAreaStyle" scroll-direction="vertical" show-scrollbar="false">
        <text class="reader-scroll-text" :style="textStyle">{{ rawText }}</text>
      </scroller>
    </div>
    <div class="reader-layout-right" :style="isPortrait ? {width:'100%',height:'64px',flexShrink:0,flexDirection:'row'} : {}"><scroller class="reader-layout-right-scroll" :style="isPortrait ? {width:'100%',height:'64px',flex:1} : {}" :scroll-direction="isPortrait ? 'horizontal' : 'vertical'" show-scrollbar="false"><div class="reader-layout-right-content" :style="isPortrait ? {width:'100%',minHeight:'64px',flexDirection:'row',alignItems:'center',justifyContent:'space-around'} : {}">
      <div :class="isPortrait ? 'rail-button reader-control-portrait' : 'rail-button'" v-if="mode === 'paged'" @click="previousPage">
        <image class="material-icon" src="/assets/icons/chevron_left.png" />
      </div>
      <div :class="isPortrait ? 'rail-button reader-control-portrait' : 'rail-button'" v-if="mode === 'paged'" @click="nextPage">
        <image class="material-icon" src="/assets/icons/chevron_right.png" />
      </div>
      <div :class="isPortrait ? 'rail-button reader-control-portrait' : 'rail-button'" v-if="!book" @click="toggleSettings">
        <image class="material-icon" src="/assets/icons/settings.png" />
      </div>
    </div></scroller></div>
    <div class="reader-layout-dialog-host">
    <!-- 目录（小说章节自动生成） -->
    <div class="reader-panel-mask page-frame-dialog-mask" v-if="tocVisible" :style="isPortrait ? {left:'0px',right:'0px',top:'0px',bottom:'0px',justifyContent:'center',alignItems:'center'} : {}" @click="closeDialog">
      <div class="toc-panel" :style="isPortrait ? {width:'432px',height:'420px',marginRight:'0px',marginBottom:'0px'} : {}" @click.stop>
        <div class="reader-panel-header" :style="{flexDirection: 'row'}">
          <text class="reader-panel-title">目录 · {{ chapters.length }} 章</text>
          <div class="reader-panel-close" @click="closeDialog">
            <image class="material-icon" src="/assets/icons/close.png" />
          </div>
        </div>
        <scroller class="toc-scroll" :style="{ flexDirection: 'row' }" scroll-direction="horizontal" show-scrollbar="false">
          <div class="toc-columns" :style="{ flexDirection: 'row', width: (chapterColumns.length * 260) + 'px' }">
            <div class="toc-column" v-for="(column, columnIndex) in chapterColumns" :key="columnIndex">
              <div class="toc-row" v-for="chapter in column" :key="chapter.index" @click="jumpToChapter(chapter.index)">
                <text :class="chapter.index === currentChapter ? 'toc-label toc-label-active' : 'toc-label'">{{ chapter.title }}</text>
                <text class="toc-page">{{ chapter.page + 1 }}</text>
              </div>
            </div>
          </div>
        </scroller>
      </div>
    </div>

    <!-- 阅读设置 -->
    <div class="reader-panel-mask page-frame-dialog-mask" v-if="settingsVisible" :style="isPortrait ? {left:'0px',right:'0px',top:'0px',bottom:'0px',justifyContent:'center',alignItems:'center'} : {}" @click="closeDialog">
      <div class="reader-panel" :style="isPortrait ? {width:'420px',marginRight:'0px',marginBottom:'0px'} : {}" @click.stop>
        <div class="reader-panel-header" :style="{flexDirection: 'row'}">
          <text class="reader-panel-title">阅读设置</text>
          <div class="reader-panel-close" @click="closeDialog">
            <image class="material-icon" src="/assets/icons/close.png" />
          </div>
        </div>
        <div class="reader-setting-row" :style="{flexDirection: 'row'}">
          <text class="reader-setting-label">字号</text>
          <div class="reader-stepper" :style="{flexDirection: 'row'}">
            <div class="reader-stepper-btn" @click="changeFontSize(-1)">
              <image class="material-icon" src="/assets/icons/remove.png" />
            </div>
            <text class="reader-stepper-value">{{ settings.fontSize }} px</text>
            <div class="reader-stepper-btn" @click="changeFontSize(1)">
              <image class="material-icon" src="/assets/icons/add.png" />
            </div>
          </div>

        </div>
        <div class="reader-setting-row" :style="{flexDirection: 'row'}">
          <text class="reader-setting-label">行距</text>
          <div class="reader-stepper" :style="{flexDirection: 'row'}">
            <div class="reader-stepper-btn" @click="changeLineHeight(-0.05)">
              <image class="material-icon" src="/assets/icons/remove.png" />
            </div>
            <text class="reader-stepper-value">{{ settings.lineHeight.toFixed(2) }} ×</text>
            <div class="reader-stepper-btn" @click="changeLineHeight(0.05)">
              <image class="material-icon" src="/assets/icons/add.png" />
            </div>
          </div>
        </div>
      </div>
    </div>
    <div class="dialog-mask pagination-loading-mask page-frame-dialog-mask" v-if="busy" :style="isPortrait ? {left:'0px',right:'0px',top:'0px',bottom:'0px'} : {}">
      <div class="dialog-card pagination-loading-card" :style="isPortrait ? {width:'420px'} : {}">
        <text class="dialog-title">{{ busyMessage || '正在处理分页' }}</text>
        <text class="dialog-description">请稍候，完成后会自动继续。</text>
      </div>
    </div>
  </div>
</template>

<script>
import { fs } from '../../utils/FileSystem/FileSystem.js'
import { buildPages, buildPagesNative, chapterIndexOf } from '../../utils/JsPagination.js'
import { parseBookFile } from '../../utils/BookFormats.js'
import { getReaderTarget, getReaderSettings, setReaderSettings, loadReaderSettings } from '../../utils/ReaderSession.js'
import { loadChunk, chunkIndexOf, CHUNK_PAGES, updateProgress, addBook } from '../../utils/Bookshelf.js'
import { textGeometry } from '../../compat/device-profile.js'

function decodeText(value) {
  if (typeof value === 'string') return value
  if (value == null) return ''
  const isBuffer = value.constructor && value.constructor.name === 'Buffer'
  if (isBuffer && typeof value.toString === 'function') {
    try { return value.toString('utf8') } catch (e) {}
  }
  let bytes = null
  if (typeof ArrayBuffer !== 'undefined' && value instanceof ArrayBuffer) {
    bytes = new Uint8Array(value)
  } else if (typeof ArrayBuffer !== 'undefined' && ArrayBuffer.isView && ArrayBuffer.isView(value)) {
    bytes = new Uint8Array(value.buffer, value.byteOffset, value.byteLength)
  } else if (Array.isArray(value)) {
    bytes = value
  } else if (typeof value.data === 'string') {
    return value.data
  }
  if (!bytes && typeof value.toString === 'function') {
    try {
      const decoded = value.toString('utf8')
      if (typeof decoded === 'string' && decoded !== '[object Object]') return decoded
    } catch (e) {}
  }
  if (!bytes) return String(value)
  let output = ''
  for (let i = 0; i < bytes.length;) {
    const b1 = bytes[i++] & 255
    if (b1 < 0x80) output += String.fromCharCode(b1)
    else if (b1 < 0xe0 && i < bytes.length) {
      output += String.fromCharCode(((b1 & 0x1f) << 6) | (bytes[i++] & 0x3f))
    } else if (b1 < 0xf0 && i + 1 < bytes.length) {
      const b2 = bytes[i++] & 0x3f
      const b3 = bytes[i++] & 0x3f
      output += String.fromCharCode(((b1 & 0x0f) << 12) | (b2 << 6) | b3)
    } else if (i + 2 < bytes.length) {
      const b2 = bytes[i++] & 0x3f
      const b3 = bytes[i++] & 0x3f
      const b4 = bytes[i++] & 0x3f
      const cp = ((b1 & 7) << 18) | (b2 << 12) | (b3 << 6) | b4
      const value = cp - 0x10000
      output += String.fromCharCode(0xd800 + (value >> 10), 0xdc00 + (value & 0x3ff))
    } else output += '\ufffd'
  }
  return output
}

// readex-nt 阅读页几何（800 × 254 横屏 → 文本区 624×230）。
// 竖屏目标（如 E7 Pro 480×640）由画像按同一公式推导，见 compat/device-profile.js。
function readerTextGeometry() {
  return textGeometry(globalThis.$deviceProfile)
}
const PAGED_MAX_CHARS = 8000000 // 超大文本降级为滚动，避免一次分页卡死
const DATA_DIR = '/userdisk/HyperFile_Data'
const HISTORY_FILE = DATA_DIR + '/reader-history.json'
const HISTORY_LIMIT = 50

export default {
  name: 'reader',
  data() {
    return {
      filePath: '',
      readerTitle: '',
      mode: 'scroll',
      rawText: '',
      pages: [],
      chapters: [],
      currentPage: 0,
      history: [],
      settings: getReaderSettings(),
      settingsVisible: false,
      tocVisible: false,
      book: null,
      chunkPages: [],
      chunkIndex: -1,
      busy: false,
      busyMessage: ''
    }
  },
  created() {
    this.loadTarget()
  },
  // 页面钩子双保险：methods 同名项供 BasePage._callRootHook 转发，顶层同名项供运行时 $options 直调。
  onShow() { if (this && this.loadTarget) this.loadTarget() },
  onHide() { if (this && this.saveProgress) this.saveProgress() },
  computed: {
    isPortrait() {
      const layout = globalThis.$deviceProfile && globalThis.$deviceProfile.layout
      return Boolean(layout) && layout.logicalHeight > layout.logicalWidth
    },
    readerLayoutClass() {
      return this.isPortrait ? 'reader-page reader-layout reader-layout-portrait' : 'reader-page reader-layout'
    },
    readerAreaStyle() {
      if (this.mode === 'scroll') return { width: '100%', height: '0px', flex: 1, minHeight: 0 }
      const geometry = readerTextGeometry()
      return { width: geometry.width + 'px', height: geometry.height + 'px' }
    },
    textStyle() {
      const geometry = readerTextGeometry()
      const style = {
        width: this.mode === 'scroll' ? '100%' : geometry.width + 'px',
        fontSize: this.settings.fontSize + 'px',
        lineHeight: (this.settings.fontSize * this.settings.lineHeight) + 'px',
        flexShrink: 0
      }
      // 滚动模式的文本必须由内容撑开高度；固定为视口高度会导致 scroller 没有可滚动距离。
      if (this.mode !== 'scroll') style.height = geometry.height + 'px'
      return style
    },
    pageText() {
      if (this.book) {
        const offset = this.currentPage - this.chunkIndex * CHUNK_PAGES
        return this.chunkPages[offset] || ''
      }
      return this.pages[this.currentPage] || ''
    },
    totalPages() {
      return this.book ? this.book.pageCount : this.pages.length
    },
    progressLabel() {
      if (this.busy) return '重新分页中…'
      const total = this.totalPages
      if (!total) return '—'
      const percent = Math.round((this.currentPage + 1) / total * 100)
      return (this.currentPage + 1) + ' / ' + total + ' 页\n' + percent + '%'
    },
    currentChapter() {
      return chapterIndexOf(this.chapters, this.currentPage)
    },
    chapterColumns() {
      const columns = []
      for (let i = 0; i < this.chapters.length; i += 2) {
        const column = []
        column.push(Object.assign({ index: i }, this.chapters[i]))
        if (this.chapters[i + 1]) {
          column.push(Object.assign({ index: i + 1 }, this.chapters[i + 1]))
        }
        columns.push(column)
      }
      return columns
    }
  },
  methods: {
    onShow() {
      this.loadTarget()
    },
    onHide() {
      this.saveProgress()
    },
    onReaderTouchStart(event) {
      if (this.mode !== 'paged' || this.busy || this.settingsVisible || this.tocVisible) return
      const points = event && (event.touches || event.changedTouches)
      const point = points && points.length ? points[0] : event
      if (!point) return
      this._readerTouchStart = {
        x: Number(point.pageX != null ? point.pageX : point.screenX) || 0,
        y: Number(point.pageY != null ? point.pageY : point.screenY) || 0
      }
    },
    onReaderTouchEnd(event) {
      const start = this._readerTouchStart
      this._readerTouchStart = null
      if (!start || this.mode !== 'paged' || this.busy || this.settingsVisible || this.tocVisible) return
      const points = event && (event.changedTouches || event.touches)
      const point = points && points.length ? points[0] : event
      if (!point) return
      const x = Number(point.pageX != null ? point.pageX : point.screenX) || 0
      const y = Number(point.pageY != null ? point.pageY : point.screenY) || 0
      const dx = x - start.x
      const dy = y - start.y
      if (Math.max(Math.abs(dx), Math.abs(dy)) < 48) return
      if (Math.abs(dy) >= Math.abs(dx)) {
        if (dy < 0) this.nextPage()
        else this.previousPage()
      } else if (dx < 0) this.nextPage()
      else this.previousPage()
    },
    async loadTarget() {
      if (this._loadingTarget) return
      this._loadingTarget = true
      try {
        await this.doLoadTarget()
      } finally {
        this._loadingTarget = false
      }
    },
    async doLoadTarget() {
      await loadReaderSettings()
      this.settings = getReaderSettings()
      // 双通道取参：ReaderSession 共享存储优先，Falcon 页面参数兜底
      const target = getReaderTarget()
      let path = target.path
      let name = target.name
      if (!path) {
        const options = this.$page && this.$page.options ? this.$page.options : {}
        path = options.path || ''
        name = options.name || ''
      }
      if (!path) {
        this.rawText = '未收到文件路径参数'
        return
      }
      if (path === this.filePath && (!target.book || (this.book && this.book.id === target.book.id))) return
      this.filePath = path
      this.readerTitle = name || path.split('/').pop() || '文本阅读器'
      if (target.book) await this.openBook(target.book)
      else await this.loadText()
    },
    async openBook(book) {
      this.book = book
      this.mode = 'paged'
      this.settings = { fontSize: book.fontSize, lineHeight: book.lineHeight }
      this.chapters = book.chapters || []
      this.currentPage = Math.min(Math.max(0, book.progress || 0), Math.max(0, book.pageCount - 1))
      this.chunkIndex = -1
      this.chunkPages = []
      await this.ensureChunkFor(this.currentPage)
    },
    async ensureChunkFor(page) {
      if (!this.book) return
      const index = chunkIndexOf(page)
      if (index === this.chunkIndex && this.chunkPages.length) return
      const pages = await loadChunk(this.book.id, index)
      this.chunkIndex = index
      this.chunkPages = pages
    },
    async goToPage(page) {
      const total = this.totalPages
      const target = Math.min(Math.max(0, page), Math.max(0, total - 1))
      if (this.book) await this.ensureChunkFor(target)
      this.currentPage = target
      this.saveProgress()
    },
    saveProgress() {
      if (this.book) {
        updateProgress(this.book.id, this.currentPage)
      } else if (this.mode === 'paged') {
        this.saveHistory()
      }
    },
    async loadText() {
      if (!this.filePath) {
        this.rawText = '文件路径无效'
        return
      }
      this.busy = true
      this.busyMessage = '正在读取并生成分页…'
      try {
        await new Promise(resolve => this.$page.setTimeout(resolve, 16))
        await this.loadHistory()
        const saved = this.history.find(item => item && item.path === this.filePath) || null
        try {
          const parsed = await parseBookFile(this.filePath)
          const decoded = String(parsed && parsed.text || '')
          this.rawText = decoded.length ? decoded : '（空文件）'
        } catch (e) {
          this.rawText = '读取失败：' + (e && e.message ? e.message : e)
          return
        }
        const extension = String(this.filePath).split('.').pop().toLowerCase()
        const isBook = extension === 'txt' || extension === 'epub' || extension === 'umd'
        if (isBook && this.rawText.length <= PAGED_MAX_CHARS) {
          this.mode = 'paged'
          this.book = null
          await this.buildPagination(0)
          if (saved && Number.isFinite(Number(saved.page))) {
            this.currentPage = Math.max(0, Math.min(Number(saved.page), this.pages.length - 1))
          }
        } else {
          this.mode = 'scroll'
        }
        await this.saveHistory()
      } finally {
        this.busy = false
        this.busyMessage = ''
      }
    },
    linesPerPage() {
      const geo = readerTextGeometry()
      return Math.max(1, Math.floor(geo.height / (this.settings.fontSize * this.settings.lineHeight)))
    },
    unitsPerLine() {
      const geo = readerTextGeometry()
      return Math.max(8, Math.floor(geo.width / (this.settings.fontSize / 2)))
    },
    async buildPagination(ratio) {
      const options = {
        unitsPerLine: this.unitsPerLine(),
        linesPerPage: this.linesPerPage()
      }
      const native = await buildPagesNative(this.rawText, options)
      const result = native ? native.result : buildPages(this.rawText, options)
      this.pages = result.pages || []
      this.chapters = result.chapters || []
      const maxIndex = Math.max(0, this.pages.length - 1)
      this.currentPage = Math.min(Math.round(ratio * maxIndex), maxIndex)
    },
    async repaginate() {
      if (this.busy) return
      this.busy = true
      this.busyMessage = '正在重新分页…'
      try {
        await new Promise(resolve => this.$page.setTimeout(resolve, 16))
        const ratio = this.pages.length > 1 ? this.currentPage / (this.pages.length - 1) : 0
        await this.buildPagination(ratio)
      } finally {
        this.busy = false
        this.busyMessage = ''
      }
    },
    previousPage() {
      this.goToPage(this.currentPage - 1)
    },
    nextPage() {
      this.goToPage(this.currentPage + 1)
    },
    jumpToChapter(index) {
      const chapter = this.chapters[index]
      if (chapter) this.goToPage(chapter.page)
      this.closeDialog()
    },
    toggleToc() {
      if (this.tocVisible) {
        this.closeDialog()
        return
      }
      this.tocVisible = true
      this.settingsVisible = false
    },
    toggleSettings() {
      if (this.settingsVisible) {
        this.closeDialog()
        return
      }
      this.settingsVisible = true
      this.tocVisible = false
    },
    closeDialog() {
      this.tocVisible = false
      this.settingsVisible = false
    },
    changeFontSize(delta) {
      const size = this.settings.fontSize + delta
      if (size < 12 || size > 32) return
      this.settings.fontSize = size
      setReaderSettings({ fontSize: size })
      if (this.book) this.rechunkBook()
      else if (this.mode === 'paged') this.repaginate()
      this.saveProgress()
    },
    changeLineHeight(delta) {
      const value = Math.round((this.settings.lineHeight + delta) * 100) / 100
      if (value < 1.2 || value > 2.2) return
      this.settings.lineHeight = value
      setReaderSettings({ lineHeight: value })
      if (this.book) this.rechunkBook()
      else if (this.mode === 'paged') this.repaginate()
      this.saveProgress()
    },
    async rechunkBook() {
      const book = this.book
      if (!book || this.busy) return
      this.busy = true
      this.busyMessage = '正在重新分页并更新缓存…'
      try {
        await new Promise(resolve => this.$page.setTimeout(resolve, 16))
        const ratio = book.pageCount > 1 ? this.currentPage / (book.pageCount - 1) : 0
        const entry = await addBook(book.path, book.name, this.settings, book.sourcePath || book.path)
        entry.progress = Math.round(ratio * Math.max(0, entry.pageCount - 1))
        await updateProgress(entry.id, entry.progress)
        await this.openBook(entry)
      } catch (e) {
        this.readerTitle = '重新分页失败：' + (e && e.message ? e.message : e)
      } finally {
        this.busy = false
        this.busyMessage = ''
      }
    },
    async loadHistory() {
      try {
        const raw = await fs.readFile(HISTORY_FILE)
        const parsed = JSON.parse(String(raw || ''))
        this.history = Array.isArray(parsed) ? parsed : []
      } catch (e) {
        this.history = []
      }
    },
    async saveHistory() {
      if (!this.filePath || this.book) return
      const record = {
        path: this.filePath,
        name: this.readerTitle,
        mode: this.mode,
        page: this.currentPage,
        updatedAt: Date.now()
      }
      const next = [record].concat(this.history.filter(item => item && item.path !== this.filePath))
        .slice(0, HISTORY_LIMIT)
      this.history = next
      try {
        await fs.mkdir(DATA_DIR)
        await fs.writeFile(HISTORY_FILE, JSON.stringify(next))
      } catch (e) {
        console.log('[HyperFile Reader] 保存阅读历史失败:', e)
      }
    },
    goBack() {
      this.saveProgress()
      this.$page.finish()
    }
  }
}
</script>

<style lang="less">

.reader-layout { width:100%; height:100%; position:relative; flex-direction:row; }
.reader-layout-portrait { flex-direction:column; }
.reader-title-portrait { flex:1; min-width:0; margin-right:8px; color:#e7e7e7; font-size:16px; font-weight:600; max-height:20px; text-overflow:ellipsis; }
.reader-layout-center-portrait { flex-direction:column; }
 .reader-control-portrait { width:40px; height:40px; border-radius:16px; }
.reader-scroll-area { width:100%; height:0; flex:1; min-height:0; padding:14px 20px; flex-direction:column; }
.reader-scroll-text { width:100%; color:#e7e7e7; flex-shrink:0; }
.reader-layout-back { position:absolute; left:0; top:8px; width:68px; height:52px; align-items:center; justify-content:center; z-index:20; }
.reader-layout-back-content { width:68px; height:52px; flex-direction:row; align-items:center; justify-content:center; }
.reader-layout-left { width:68px; height:100%; flex-shrink:0; flex-direction:column; padding-top:64px; }
.reader-layout-left-scroll { width:68px; height:0; flex:1; }
.reader-layout-left-content { width:68px; min-height:100%; flex-direction:column; align-items:center; justify-content:center; }
.reader-layout-left-items { width:52px; align-self:center; flex-direction:column; align-items:center; justify-content:center; }
.reader-layout-center { width:0; min-width:0; height:100%; flex:1; min-height:0; flex-direction:column; }
.reader-scroll-area { width:100%; height:100%; flex:1; min-height:0; padding:16px 18px; }
.reader-scroll-text { width:100%; color:#e7e7e7; }
.reader-layout-right { width:76px; height:100%; flex-shrink:0; flex-direction:column; }
.reader-layout-right-scroll { width:76px; height:0; flex:1; }
.reader-layout-right-content { width:76px; min-height:100%; flex-direction:column; align-items:center; justify-content:center; }
.reader-layout-dialog-host { position:absolute; left:0; right:0; top:0; bottom:0; z-index:40; }
.reader-panel-mask { position:absolute; left:0; right:0; top:0; bottom:0; background-color:rgba(0,0,0,0.55); align-items:center; justify-content:center; }
.toc-panel { width:90%; max-width:720px; height:224px; max-height:224px; padding:12px; background-color:#202124; flex-direction:column; }
.toc-scroll { width:100%; height:0; flex:1; flex-direction:row; }
.toc-columns { height:100%; flex-direction:row; }
.toc-column { width:260px; height:100%; flex-shrink:0; flex-direction:column; padding-right:8px; }
.toc-row { width:252px; height:42px; flex-shrink:0; flex-direction:row; align-items:center; padding-left:8px; padding-right:8px; }
.toc-label { flex:1; color:#e8eaed; font-size:13px; }
.toc-label-active { color:#a8c7fa; }
.toc-page { width:34px; color:#9aa0a6; font-size:11px; text-align:right; }

@import '../../styles/material.less';
</style>
