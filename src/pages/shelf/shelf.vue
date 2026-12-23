<!-- 书架：选中书籍后在详情面板中选择阅读、设置或删除。 -->
<template>
  <div class="app-page">
    <div class="app-topbar">
      <div class="icon-btn" @click="goBack">
        <image class="material-icon" src="/assets/icons/arrow_back.png" />
      </div>
      <text class="app-title">书架</text>
      <div class="top-spacer"></div>
      <div class="icon-btn gap-left" @click="openDefaultSettings">
        <image class="material-icon" src="/assets/icons/settings.png" />
      </div>
      <div class="icon-btn gap-left" @click="refresh">
        <image class="material-icon" src="/assets/icons/refresh.png" />
      </div>
    </div>

    <div class="local-status" v-if="loading || books.length === 0">
      <text class="empty-text">{{ loading ? '正在读取书架…' : '书架空空的，在文件操作里把 TXT、EPUB 或 UMD 加入书架吧' }}</text>
    </div>
    <div v-else class="shelf-content" :style="shelfContentStyle">
      <scroller class="shelf-book-list" :style="bookListStyle" :scroll-y="isPortrait" :scroll-direction="isPortrait ? 'vertical' : 'horizontal'" show-scrollbar="false">
        <div :class="bookCardClass(book)" :style="bookCardStyle" v-for="book in books" :key="book.id" @click="selectBook(book)">
          <div :class="isPortrait ? 'local-card-cover local-card-cover-portrait' : 'local-card-cover'">
            <image class="local-card-icon" src="/assets/icons/text.png" />
          </div>
          <div :class="isPortrait ? 'local-card-name-viewport local-card-name-viewport-portrait' : 'local-card-name-viewport'">
            <text :class="book.name && book.name.length > 12 ? 'local-card-name local-card-name-marquee' : 'local-card-name'">{{ book.name }}</text>
          </div>
          <text class="local-card-meta">{{ book.format || 'TXT' }} · {{ book.pageCount }} 页 · 已读 {{ percentOf(book) }}%</text>
        </div>
      </scroller>

      <div v-if="selectedBook" class="shelf-detail-panel" :style="detailPanelStyle">
        <scroller class="shelf-detail-scroll" scroll-y="true" show-scrollbar="false">
          <text class="shelf-detail-title">{{ selectedBook.name }}</text>
          <text class="shelf-detail-meta">{{ selectedBook.format || 'TXT' }} · {{ selectedBook.pageCount }} 页</text>
          <text class="shelf-detail-meta">阅读进度 {{ percentOf(selectedBook) }}%</text>
          <text class="shelf-detail-path">{{ selectedBook.path }}</text>
        </scroller>
        <div class="shelf-detail-actions">
          <div class="shelf-detail-button shelf-detail-button-primary" @click="openBook(selectedBook)">
            <text class="shelf-detail-button-label shelf-detail-button-primary-label">开始阅读</text>
          </div>
          <div class="shelf-detail-secondary-actions">
            <div class="shelf-detail-button shelf-detail-button-secondary" @click="openBookSettings(selectedBook)">
              <text class="shelf-detail-button-label">书籍设置</text>
            </div>
            <div class="shelf-detail-button shelf-detail-button-secondary shelf-detail-button-danger" @click="askRemove(selectedBook)">
              <text class="shelf-detail-button-label shelf-detail-button-danger-label">删除</text>
            </div>
          </div>
        </div>
      </div>
    </div>

    <div class="toast" v-if="toast">
      <text class="toast-text">{{ toast }}</text>
    </div>

    <div class="dialog-mask" v-if="removeTarget">
      <div class="dialog-card">
        <text class="dialog-title">删除书籍</text>
        <text class="dialog-description">删除《{{ removeTarget.name }}》会移除书架保存的原件和分页缓存；原目录中的文件不受影响。确认？</text>
        <div class="dialog-actions">
          <div class="dialog-button" @click="removeTarget = null">
            <text class="dialog-button-label">取消</text>
          </div>
          <div class="dialog-button dialog-button-primary" @click="deleteBook">
            <text class="dialog-button-primary-label">删除</text>
          </div>
        </div>
      </div>
    </div>
  </div>
</template>

<script>
import { listBooks, removeBook } from '../../utils/Bookshelf.js'
import { setReaderTarget, loadReaderSettings } from '../../utils/ReaderSession.js'
import { withTimeout } from '../../utils/async.js'

export default {
  name: 'shelf',
  data() {
    return {
      books: [],
      selectedBook: null,
      loading: false,
      refreshPromise: null,
      removeTarget: null,
      toast: ''
    }
  },
  computed: {
    isPortrait() {
      const layout = globalThis.$deviceProfile && globalThis.$deviceProfile.layout
      return Boolean(layout) && layout.logicalHeight > layout.logicalWidth
    },
    shelfContentStyle() {
      return this.isPortrait ? { flexDirection: 'column' } : {}
    },
    bookListStyle() {
      if (!this.isPortrait) return { flexDirection: 'row' }
      return {
        width: '100%',
        height: '0px',
        flex: 1,
        flexDirection: 'row',
        flexWrap: 'wrap',
        alignContent: 'flex-start'
      }
    },
    detailPanelStyle() {
      if (!this.isPortrait) return {}
      return {
        width: '100%',
        height: '0px',
        flex: 1,
        marginLeft: '0px',
        marginTop: '8px'
      }
    },
    bookCardStyle() {
      return this.isPortrait
        ? { width: '48%', height: '144px', marginRight: '2%', marginBottom: '12px', padding: '12px', flexShrink: 0 }
        : {}
    }
  },
  created() {
    console.log('[HyperFile][shelf] created: start refresh')
    this.refresh()
  },
  onShow() { if (this && this.refresh) this.refresh() },
  methods: {
    onShow() {
      this.refresh()
    },
    openDefaultSettings() {
      $falcon.navTo('shelf-settings')
    },
    openBookSettings(book) {
      $falcon.navTo('shelf-settings', { bookId: book.id })
    },
    refresh() {
      if (this.refreshPromise) return this.refreshPromise
      console.log('[HyperFile][shelf] refresh: begin')
      this.loading = true
      const task = withTimeout((async () => {
        await loadReaderSettings()
        this.books = await listBooks()
        if (this.selectedBook) {
          this.selectedBook = this.books.find(book => book.id === this.selectedBook.id) || null
        }
        console.log('[HyperFile][shelf] refresh: complete, books=', this.books.length)
      })(), 15000, '书架读取')
      this.refreshPromise = task
      task.then(
        () => {
          this.loading = false
          if (this.refreshPromise === task) this.refreshPromise = null
        },
        (e) => {
          console.log('[HyperFile][shelf] refresh: failed', e)
          this.loading = false
          this.showToast('书架读取失败：' + (e && e.message ? e.message : e))
          if (this.refreshPromise === task) this.refreshPromise = null
        }
      )
      return task
    },
    percentOf(book) {
      if (!book.pageCount) return 0
      return Math.round(((book.progress || 0) + 1) / book.pageCount * 100)
    },
    bookCardClass(book) {
      const selected = this.selectedBook && this.selectedBook.id === book.id
      return this.isPortrait
        ? (selected ? 'local-file-card local-file-card-portrait local-file-card-selected' : 'local-file-card local-file-card-portrait')
        : (selected ? 'local-file-card local-file-card-selected' : 'local-file-card')
    },
    selectBook(book) {
      this.selectedBook = this.selectedBook && this.selectedBook.id === book.id ? null : book
    },
    openBook(book) {
      setReaderTarget(book.path, book.name, book)
      $falcon.navTo('reader')
    },
    askRemove(book) {
      this.removeTarget = book
    },
    async deleteBook() {
      const book = this.removeTarget
      this.removeTarget = null
      if (!book) return
      try {
        this.books = await removeBook(book.id)
        if (this.selectedBook && this.selectedBook.id === book.id) this.selectedBook = null
        this.showToast('书籍已删除')
      } catch (e) {
        this.showToast('删除失败：' + (e && e.message ? e.message : e))
      }
    },
    showToast(msg) {
      this.toast = msg
      this.$page.setTimeout(() => { this.toast = '' }, 3000)
    },
    goBack() {
      this.$page.finish()
    }
  }
}
</script>

<style lang="less">
@import '../../styles/material.less';
</style>
