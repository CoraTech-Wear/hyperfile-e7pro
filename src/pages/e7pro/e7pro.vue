<template>
  <div class="e7pro-page">
    <!-- 顶栏：路径 + 三个圆钮 -->
    <div class="e7pro-topbar">
      <div class="e7pro-title-wrap">
        <text class="e7pro-title">{{ topbarTitle }}</text>
      </div>
      <div class="e7pro-actions">
        <div class="e7pro-round" @click="OpenSelectedEntry">
          <image class="e7pro-round-icon" src="/assets/icons/open_in_new.png" />
        </div>
        <div :class="menuVisible ? 'e7pro-round e7pro-round-active' : 'e7pro-round'" @click="ToggleOnScreenMenu">
          <image class="e7pro-round-icon" src="/assets/icons/menu.png" />
        </div>
        <div class="e7pro-round" @click="RefreshCurrent">
          <image class="e7pro-round-icon" src="/assets/icons/refresh_outline.png" />
        </div>
      </div>
    </div>

    <!-- 卡片区 -->
    <div class="e7pro-card-area">
      <div class="e7pro-card" :style="{ borderTopLeftRadius: '20px', borderTopRightRadius: '20px', borderBottomLeftRadius: '0px', borderBottomRightRadius: '0px' }">
        <div class="e7pro-card-head">
          <div class="e7pro-card-head-left">
            <image class="e7pro-card-head-icon" :src="cardHeadIcon" />
            <text class="e7pro-card-head-title">{{ cardHeadTitle }}</text>
          </div>
          <div class="e7pro-card-info" @click.stop="ShowSelectedProperties">
            <image class="e7pro-info-icon" src="/assets/icons/info_outline.png" />
          </div>
        </div>

        <!-- 文件浏览 -->
        <div class="e7pro-body" v-if="tab === 'local'">
          <div v-if="localLoading || localError || entries.length === 0" class="e7pro-status">
            <text v-if="localLoading" class="e7pro-empty-text">正在读取目录…</text>
            <text v-else-if="localError" class="e7pro-error-text">{{ localError }}</text>
            <text v-else class="e7pro-empty-text">此目录为空</text>
          </div>
          <scroller v-else class="e7pro-list" scroll-direction="vertical" show-scrollbar="false">
            <div :class="selectedEntry && selectedEntry.path === entry.path ? 'e7pro-row e7pro-row-selected' : 'e7pro-row'" v-for="entry in entries" :key="entry.path" @click="TapEntry(entry)">
              <image class="e7pro-row-icon" :src="iconFor(entry)" />
              <div class="e7pro-row-copy">
                <text class="e7pro-row-name">{{ entry.name }}</text>
                <text class="e7pro-row-meta">{{ entry.isDirectory ? '文件夹' : formatSize(entry.size) }}</text>
              </div>
              <image class="e7pro-row-chevron" src="/assets/icons/chevron_right.png" />
            </div>
          </scroller>
        </div>

        <!-- 应用 -->
        <div class="e7pro-body" v-else-if="tab === 'apps'">
          <scroller class="e7pro-list" scroll-direction="vertical" show-scrollbar="false">
            <div class="e7pro-row" v-for="app in appEntries" :key="app.action" @click="openApp(app)">
              <image class="e7pro-row-icon" :src="app.icon" />
              <div class="e7pro-row-copy">
                <text class="e7pro-row-name">{{ app.name }}</text>
                <text class="e7pro-row-meta">{{ app.description }}</text>
              </div>
              <image class="e7pro-row-chevron" src="/assets/icons/chevron_right.png" />
            </div>
          </scroller>
        </div>

        <!-- 设置 -->
        <div class="e7pro-body" v-else-if="tab === 'settings'">
          <scroller class="e7pro-list" scroll-direction="vertical" show-scrollbar="false">
            <text class="e7pro-section">设备与服务</text>
            <div class="e7pro-set-row">
              <div class="e7pro-set-copy">
                <text class="e7pro-set-name">HTTP 文件共享服务</text>
                <text class="e7pro-set-desc">{{ running ? '独立服务正在运行' : '当前已停止' }}</text>
              </div>
              <text class="e7pro-set-value">{{ running ? '运行中' : '已停止' }}</text>
            </div>
            <div class="e7pro-set-row">
              <div class="e7pro-set-copy">
                <text class="e7pro-set-name">共享目录</text>
                <text class="e7pro-set-desc">/userdisk/Favorite/HyperFile</text>
              </div>
            </div>
            <text class="e7pro-section">设备维护</text>
            <div class="e7pro-row" @click="EnableADB">
              <image class="e7pro-row-icon" src="/assets/icons/settings_outline.png" />
              <div class="e7pro-row-copy">
                <text class="e7pro-row-name">打开 ADB</text>
                <text class="e7pro-row-meta">启用设备的 ADB 调试标记</text>
              </div>
              <text class="e7pro-row-action">执行</text>
            </div>
            <div class="e7pro-row" @click="RunDiagnostics">
              <image class="e7pro-row-icon" src="/assets/icons/settings_outline.png" />
              <div class="e7pro-row-copy">
                <text class="e7pro-row-name">HTTP 服务诊断</text>
                <text class="e7pro-row-meta">检查程序文件、启动状态与运行日志</text>
              </div>
              <text class="e7pro-row-action">查看</text>
            </div>
            <text class="e7pro-section">关于</text>
            <div class="e7pro-row" @click="OpenAbout">
              <image class="e7pro-row-icon" src="/assets/icons/info_outline.png" />
              <div class="e7pro-row-copy">
                <text class="e7pro-row-name">关于 HyperApps</text>
                <text class="e7pro-row-meta">版本 {{ appVersion }} · 提交 {{ buildCommit }}</text>
              </div>
              <text class="e7pro-row-action">查看</text>
            </div>
          </scroller>
        </div>

        <!-- 通知 -->
        <div class="e7pro-body" v-else>
          <div v-if="notifications.length === 0" class="e7pro-status">
            <text class="e7pro-empty-text">暂无通知</text>
          </div>
          <scroller v-else class="e7pro-list" scroll-direction="vertical" show-scrollbar="false">
            <div class="e7pro-notice-card" v-for="item in notifications" :key="item.id">
              <div class="e7pro-notice-head">
                <text class="e7pro-notice-title">{{ item.title }}</text>
                <text class="e7pro-notice-state">{{ stateText(item.status) }}</text>
              </div>
              <text class="e7pro-notice-message">{{ item.message }}</text>
              <div class="e7pro-notice-track" v-if="item.status === 'active' && item.progress >= 0">
                <div class="e7pro-notice-fill" :style="{ width: Math.max(0, Math.min(100, item.progress)) + '%' }"></div>
              </div>
              <div class="e7pro-notice-foot">
                <text class="e7pro-notice-percent">{{ item.status === 'active' ? (item.progress >= 0 ? item.progress + '%' : '进行中') : (item.status === 'failed' ? '失败' : '完成') }}</text>
                <text class="e7pro-notice-remove" @click="removeNotificationItem(item.id)">移除</text>
              </div>
            </div>
            <div class="e7pro-notice-clear" @click="clearCompleted">
              <text class="e7pro-notice-clear-label">清除已完成通知</text>
            </div>
          </scroller>
        </div>
      </div>
    </div>

    <!-- 底部导航 -->
    <div class="e7pro-bottom">
      <div class="e7pro-nav-capsule">
        <div :class="tab === 'local' ? 'e7pro-nav-item e7pro-nav-item-active' : 'e7pro-nav-item'" @click="switchTab('local')">
          <image class="e7pro-nav-icon" :src="tab === 'local' ? '/assets/icons/folder.png' : '/assets/icons/folder_outline.png'" />
          <text :class="tab === 'local' ? 'e7pro-nav-label e7pro-nav-label-active' : 'e7pro-nav-label'">文件浏览</text>
        </div>
        <div :class="tab === 'apps' ? 'e7pro-nav-item e7pro-nav-item-active' : 'e7pro-nav-item'" @click="switchTab('apps')">
          <image class="e7pro-nav-icon" src="/assets/icons/widgets.png" />
          <text :class="tab === 'apps' ? 'e7pro-nav-label e7pro-nav-label-active' : 'e7pro-nav-label'">应用</text>
        </div>
        <div :class="tab === 'settings' ? 'e7pro-nav-item e7pro-nav-item-active' : 'e7pro-nav-item'" @click="switchTab('settings')">
          <image class="e7pro-nav-icon" :src="tab === 'settings' ? '/assets/icons/settings.png' : '/assets/icons/settings_outline.png'" />
          <text :class="tab === 'settings' ? 'e7pro-nav-label e7pro-nav-label-active' : 'e7pro-nav-label'">设置</text>
        </div>
      </div>
      <div :class="tab === 'notifications' ? 'e7pro-nav-single e7pro-nav-single-active' : 'e7pro-nav-single'" @click="switchTab('notifications')">
        <div class="e7pro-nav-item">
          <image class="e7pro-nav-icon" src="/assets/icons/notifications.png" />
          <text :class="tab === 'notifications' ? 'e7pro-nav-label e7pro-nav-label-active' : 'e7pro-nav-label'">通知</text>
        </div>
      </div>
    </div>

    <!-- OnScreenMenu：打开方式 + 文件操作 -->
    <div class="e7pro-menu" v-if="menuVisible" :style="{ height: menuHeight }">
      <scroller class="e7pro-menu-scroll" scroll-direction="vertical" show-scrollbar="false">
        <text class="e7pro-menu-group" v-if="menuOpenItems.length > 0">打开方式</text>
        <div class="e7pro-menu-item" v-for="item in menuOpenItems" :key="'open-' + item.key" @click="HandleOpenOption(item)">
          <image class="e7pro-menu-icon" :src="item.icon" />
          <text class="e7pro-menu-label">{{ item.label }}</text>
        </div>
        <text class="e7pro-menu-group" v-if="menuOpItems.length > 0">文件操作</text>
        <div class="e7pro-menu-item" v-for="item in menuOpItems" :key="'op-' + item.key" @click="HandleMenuOperation(item)">
          <image class="e7pro-menu-icon" :src="item.icon" />
          <text class="e7pro-menu-label">{{ item.label }}</text>
        </div>
        <text class="e7pro-menu-empty" v-if="menuOpenItems.length === 0 && menuOpItems.length === 0">请先在列表中选择一个文件</text>
      </scroller>
    </div>

    <!-- 提示 -->
    <div class="toast" v-if="toast">
      <text class="toast-text">{{ toast }}</text>
    </div>

    <!-- 文件属性 -->
    <div class="dialog-mask" v-if="showProperties">
      <div class="dialog-card" :style="dialogCardStyle">
        <text class="dialog-title">文件属性</text>
        <text class="dialog-description">名称：{{ selectedEntry ? selectedEntry.name : '未选择' }}</text>
        <text class="dialog-description">类型：{{ selectedEntry ? (selectedEntry.isDirectory ? '文件夹' : (selectedEntry.extension || '未知格式')) : '—' }}</text>
        <text class="dialog-description">大小：{{ selectedEntry ? (selectedEntry.isDirectory ? '—' : formatSize(selectedEntry.size)) : '—' }}</text>
        <text class="dialog-path">{{ selectedEntry ? selectedEntry.path : '' }}</text>
        <div class="dialog-actions">
          <div class="dialog-button dialog-button-primary" @click="showProperties = false">
            <text class="dialog-button-primary-label">关闭</text>
          </div>
        </div>
      </div>
    </div>

    <!-- 移动 -->
    <div class="dialog-mask" v-if="showMovePicker">
      <div class="dialog-card move-picker-card" :style="movePickerStyle">
        <text class="dialog-title">移动到文件夹</text>
        <text class="dialog-description">{{ moveTargetPath }}</text>
        <div class="move-picker-toolbar">
          <div class="dialog-button" @click="moveTargetUp">
            <text class="dialog-button-label">上级</text>
          </div>
          <div class="dialog-button dialog-button-primary" @click="ConfirmMove">
            <text class="dialog-button-primary-label">移动到此处</text>
          </div>
          <div class="dialog-button" @click="cancelMove">
            <text class="dialog-button-label">取消</text>
          </div>
        </div>
        <text v-if="moveError" class="error-text">{{ moveError }}</text>
        <scroller class="move-picker-scroll" scroll-direction="vertical" show-scrollbar="false">
          <text v-if="moveLoading" class="empty-text">正在读取文件夹…</text>
          <div class="move-folder-row" v-for="folder in moveDirectories" :key="folder.path" @click="openMoveFolder(folder)">
            <image class="move-folder-icon" src="/assets/icons/folder.png" />
            <text class="move-folder-name">{{ folder.name }}</text>
            <text class="move-folder-chevron">打开 ›</text>
          </div>
          <text v-if="!moveLoading && !moveError && moveDirectories.length === 0" class="empty-text">此处没有子文件夹</text>
        </scroller>
      </div>
    </div>

    <!-- 重命名 -->
    <div class="dialog-mask" v-if="showRename">
      <div class="dialog-card" :style="dialogCardStyle">
        <text class="dialog-title">重命名</text>
        <input class="e7pro-input" :value="renameValue" @input="onRenameInput" placeholder="输入新文件名" maxlength="128" />
        <div class="dialog-actions">
          <div class="dialog-button" @click="CancelRename">
            <text class="dialog-button-label">取消</text>
          </div>
          <div class="dialog-button dialog-button-primary" @click="ConfirmRename">
            <text class="dialog-button-primary-label">保存</text>
          </div>
        </div>
      </div>
    </div>

    <!-- 删除 -->
    <div class="dialog-mask" v-if="showDelete">
      <div class="dialog-card" :style="dialogCardStyle">
        <text class="dialog-title">删除文件</text>
        <text class="dialog-description">确认删除《{{ selectedEntry ? selectedEntry.name : '' }}》？删除后无法恢复。</text>
        <div class="dialog-actions">
          <div class="dialog-button" @click="showDelete = false">
            <text class="dialog-button-label">取消</text>
          </div>
          <div class="dialog-button dialog-button-primary" @click="ConfirmDelete">
            <text class="dialog-button-primary-label">删除</text>
          </div>
        </div>
      </div>
    </div>

    <!-- 安装 AMR -->
    <div class="dialog-mask" v-if="showInstallConfirm">
      <div class="dialog-card" :style="dialogCardStyle">
        <text class="dialog-title">{{ isPendingSelfUpdate ? '更新 HyperFile' : '安装应用' }}</text>
        <text v-if="isPendingSelfUpdate" class="dialog-description">已识别为当前 HyperFile。确认后将由独立更新器替换应用，完成后自动重新启动。</text>
        <text v-if="installInfoLoading" class="dialog-description">正在读取 AMR 应用信息…</text>
        <text v-else-if="pendingInstallInfo" class="dialog-description">应用名称：{{ pendingInstallInfo.appName || '未提供' }}</text>
        <text v-if="pendingInstallInfo" class="dialog-description">App ID：{{ pendingInstallInfo.appid || '未提供' }}</text>
        <text v-if="pendingInstallInfo" class="dialog-description">版本：{{ pendingInstallInfo.version || '未提供' }}</text>
        <text v-if="pendingInstallInfo && pendingInstallInfo.description" class="dialog-description">简介：{{ pendingInstallInfo.description }}</text>
        <text v-if="!installInfoLoading && !pendingInstallInfo" class="dialog-description">{{ pendingInstallInfoError || '未读取到应用信息' }}</text>
        <text class="dialog-path">{{ pendingInstallPath }}</text>
        <div class="dialog-actions">
          <div class="dialog-button" @click="showInstallConfirm = false">
            <text class="dialog-button-label">取消</text>
          </div>
          <div class="dialog-button dialog-button-primary" @click="InstallLocalAmr">
            <text class="dialog-button-label dialog-button-primary-label">{{ installInfoLoading ? '读取中…' : (isPendingSelfUpdate ? '更新' : '安装') }}</text>
          </div>
        </div>
      </div>
    </div>

    <!-- 运行脚本确认 -->
    <div class="dialog-mask" v-if="showScriptConfirm">
      <div class="dialog-card" :style="dialogCardStyle">
        <text class="dialog-title">运行 Shell 脚本</text>
        <text class="dialog-description">安全提示：脚本会以当前应用权限执行系统命令，可能修改或删除文件、改变系统设置。只运行你自己编写或确认可信的脚本。</text>
        <text class="dialog-path">{{ pendingScriptPath }}</text>
        <text class="dialog-description">若文件没有执行权限，HyperFile 会先尝试添加执行权限（chmod +x），然后运行。</text>
        <div class="dialog-actions">
          <div class="dialog-button" @click="showScriptConfirm = false">
            <text class="dialog-button-label">取消</text>
          </div>
          <div class="dialog-button dialog-button-primary" @click="RunShellScript">
            <text class="dialog-button-label dialog-button-primary-label">确认运行</text>
          </div>
        </div>
      </div>
    </div>

    <!-- 任务输出 -->
    <div class="dialog-mask" v-if="showScriptResult">
      <div class="dialog-card diagnostics-card">
        <text class="dialog-title">{{ scriptRunning ? '脚本运行中' : '脚本运行结果' }}</text>
        <text class="diagnostic-label">{{ scriptResultTitle }}</text>
        <scroller class="diagnostics-scroll" scroll-direction="vertical" show-scrollbar="false">
          <text class="script-output">{{ scriptResultText }}</text>
        </scroller>
        <div class="dialog-actions">
          <div class="dialog-button dialog-button-primary" @click="showScriptResult = false">
            <text class="dialog-button-label dialog-button-primary-label">关闭</text>
          </div>
        </div>
      </div>
    </div>

    <!-- HTTP 诊断 -->
    <div class="dialog-mask" v-if="showDiagnostics">
      <div class="dialog-card diagnostics-card">
        <text class="dialog-title">HTTP 服务诊断</text>
        <scroller class="diagnostics-scroll" scroll-direction="vertical" show-scrollbar="false">
          <div class="diagnostic-row" v-for="line in diagnosticLines" :key="line.label">
            <text class="diagnostic-label">{{ line.label }}</text>
            <text class="diagnostic-value">{{ line.value }}</text>
          </div>
        </scroller>
        <div class="dialog-actions">
          <div class="dialog-button dialog-button-primary" @click="showDiagnostics = false">
            <text class="dialog-button-label dialog-button-primary-label">关闭</text>
          </div>
        </div>
      </div>
    </div>
  </div>
</template>

<script>
import { fs, copyPath } from '../../utils/FileSystem/FileSystem.js'
import { withTimeout } from '../../utils/async.js'
import { setReaderTarget, getReaderSettings, loadReaderSettings } from '../../utils/ReaderSession.js'
import { addBook } from '../../utils/Bookshelf.js'
import BuildInfo from '../../utils/BuildInfo.js'
function readInputValue(event, fallback) {
  if (typeof event === 'string') return event
  if (event && typeof event.value === 'string') return event.value
  if (event && event.detail && typeof event.detail.value === 'string') return event.detail.value
  if (event && event.target && typeof event.target.value === 'string') return event.target.value
  return fallback == null ? '' : String(fallback)
}
import { getNotifications, removeNotification, clearCompletedNotifications } from '../../utils/Notifications.js'
const HYPERFILE_APP_ID = '8026111800000002'
const UPLOAD_DIR = '/userdisk/Favorite/HyperFile'
const DATA_DIR = '/userdisk/HyperFile_Data'
const LAST_PATH_FILE = DATA_DIR + '/last-directory.json'

async function getHttp() {
  return import('hyperfile_http').then((m) => m.default || m)
}

async function renamePath(source, destination) {
  const native = await import('hyperfile_local_ops')
  const api = native && (native.default || native)
  if (!api || typeof api.renamePath !== 'function') throw new Error('当前版本的 hyperfile_local_ops 不支持原生 renamePath')
  return api.renamePath(source, destination)
}

function isDirectory(item) {
  if (typeof item.isDirectory === 'function') return item.isDirectory()
  if (typeof item.isDirectory === 'boolean') return item.isDirectory
  return false
}

function normalizePath(path) {
  const value = String(path || '/').replace(/\\/g, '/')
  const parts = value.split('/')
  const normalized = []
  for (let i = 0; i < parts.length; i++) {
    if (!parts[i] || parts[i] === '.') continue
    if (parts[i] === '..') normalized.pop()
    else normalized.push(parts[i])
  }
  return '/' + normalized.join('/')
}

function joinPath(parent, name) {
  return (parent === '/' ? '' : parent) + '/' + name
}

const EXT_ICONS = {
  PDF: 'pdf',
  TXT: 'text', MD: 'text', LOG: 'text', NOTE: 'text', SRT: 'text', INI: 'text', CFG: 'text', CONF: 'text',
  DOC: 'doc', DOCX: 'doc', RTF: 'doc', ODT: 'doc', WPS: 'doc',
  XLS: 'sheet', XLSX: 'sheet', CSV: 'sheet', ODS: 'sheet',
  PPT: 'slides', PPTX: 'slides', ODP: 'slides',
  JPG: 'image', JPEG: 'image', PNG: 'image', GIF: 'image', WEBP: 'image', BMP: 'image', SVG: 'image', ICO: 'image',
  MP3: 'audio', WAV: 'audio', FLAC: 'audio', AAC: 'audio', M4A: 'audio', OGG: 'audio', WMA: 'audio', MID: 'audio',
  MP4: 'video', MKV: 'video', AVI: 'video', MOV: 'video', FLV: 'video', WMV: 'video', WEBM: 'video', '3GP': 'video', RMVB: 'video',
  ZIP: 'archive', RAR: 'archive', '7Z': 'archive', TAR: 'archive', GZ: 'archive', TGZ: 'archive', BZ2: 'archive', XZ: 'archive',
  APK: 'apk',
  AMR: 'package',
  SH: 'code', JS: 'code', PY: 'code', C: 'code', CPP: 'code', H: 'code', JAVA: 'code', TS: 'code',
  JSON: 'code', XML: 'code', YML: 'code', YAML: 'code', CSS: 'code', LUA: 'code', SQL: 'code',
  HTML: 'web', HTM: 'web', URL: 'web'
}

function iconPathForName(name, directory) {
  if (directory) return '/assets/icons/folder.png'
  const value = String(name || '')
  const dot = value.lastIndexOf('.')
  const ext = dot > 0 ? value.slice(dot + 1).toUpperCase() : ''
  return '/assets/icons/' + (EXT_ICONS[ext] || 'file') + '.png'
}

const TEXT_EXTS = {
  TXT: 1, EPUB: 1, UMD: 1, MD: 1, LOG: 1, NOTE: 1, SRT: 1, INI: 1, CFG: 1, CONF: 1,
  JSON: 1, XML: 1, YML: 1, YAML: 1, CSV: 1,
  SH: 1, JS: 1, PY: 1, C: 1, CPP: 1, H: 1, JAVA: 1, TS: 1, CSS: 1, LUA: 1, SQL: 1,
  HTML: 1, HTM: 1
}

const IMAGE_EXTS = { JPG: 1, JPEG: 1, PNG: 1, GIF: 1, WEBP: 1, BMP: 1 }

const VIDEO_EXTS = {
  MP4: 1, MKV: 1, AVI: 1, MOV: 1, FLV: 1, WMV: 1, WEBM: 1,
  '3GP': 1, RMVB: 1, M4V: 1, MPEG: 1, MPG: 1, TS: 1
}

export default {
  name: 'e7pro',
  data() {
    return {
      tab: 'local',
      currentPath: UPLOAD_DIR,
      lastPathRestored: false,
      initialLoadPromise: null,
      entries: [],
      localLoading: false,
      localError: '',
      selectedEntry: null,
      menuVisible: false,
      running: false,
      toast: '',
      appVersion: BuildInfo.version || '0.2.0',
      buildCommit: BuildInfo.commit || 'local',
      textExtensions: TEXT_EXTS,
      imageExtensions: IMAGE_EXTS,
      videoExtensions: VIDEO_EXTS,
      appEntries: [
        { name: '桌面', description: '桌面与壁纸', icon: '/assets/icons/apps.png', action: 'desktop' },
        { name: 'Readex 书架', description: '阅读进度与书架', icon: '/assets/icons/menu_book.png', action: 'shelf' },
        { name: '独立阅读器', description: '独立阅读应用', icon: '/assets/icons/menu_book.png', action: 'standalone-reader' },
        { name: '视频播放器组件', description: '组件安装与更新', icon: '/assets/icons/video.png', action: 'component-manager' },
        { name: 'Apps Gallery 设置', description: '频道与下载源', icon: '/assets/icons/package.png', action: 'app-store-settings' },
        { name: '应用更新', description: '检查并安装新版本', icon: '/assets/icons/history.png', action: 'app-update' }
      ],
      notifications: [],
      noticeTimer: null,
      showProperties: false,
      showMovePicker: false,
      movingEntry: null,
      moveTargetPath: '',
      moveDirectories: [],
      moveLoading: false,
      moveLoadGeneration: 0,
      moveError: '',
      showRename: false,
      renameValue: '',
      showDelete: false,
      showInstallConfirm: false,
      pendingInstallPath: '',
      pendingInstallInfo: null,
      pendingInstallInfoError: '',
      installInfoLoading: false,
      showScriptConfirm: false,
      pendingScriptPath: '',
      showScriptResult: false,
      scriptResultTitle: '',
      scriptResultText: '',
      scriptRunning: false,
      showDiagnostics: false,
      diagnosticLines: [],
      clipboardPath: '',
      clipboardName: '',
      clipboardIsDirectory: false
    }
  },
  created() {
    this.initializePage()
  },
  computed: {
    topbarTitle() {
      if (this.tab === 'local') return this.currentPath
      if (this.tab === 'apps') return '应用'
      if (this.tab === 'settings') return '设置'
      return '通知'
    },
    cardHeadTitle() {
      if (this.tab === 'local') {
        if (!this.currentPath || this.currentPath === '/') return '根目录'
        const parts = this.currentPath.split('/').filter(Boolean)
        return parts.length ? parts[parts.length - 1] : '根目录'
      }
      if (this.tab === 'apps') return '应用'
      if (this.tab === 'settings') return '设置'
      return '通知'
    },
    cardHeadIcon() {
      if (this.tab === 'local') return '/assets/icons/folder_outline.png'
      if (this.tab === 'apps') return '/assets/icons/widgets.png'
      if (this.tab === 'settings') return '/assets/icons/settings_outline.png'
      return '/assets/icons/notifications.png'
    },
    dialogCardStyle() {
      return { width: '360px', padding: '16px' }
    },
    movePickerStyle() {
      return { width: '360px', height: '280px', padding: '16px' }
    },
    isPendingSelfUpdate() {
      return !!this.pendingInstallInfo && this.pendingInstallInfo.appid === HYPERFILE_APP_ID
    },
    menuOpenItems() {
      const entry = this.selectedEntry
      if (!entry || this.tab !== 'local') return []
      const items = []
      if (entry.isDirectory) {
        items.push({ key: 'enter', label: '打开文件夹', icon: '/assets/icons/folder_open.png' })
        return items
      }
      if (this.textExtensions[entry.extension]) items.push({ key: 'read', label: '文本阅读器', icon: '/assets/icons/menu_book.png' })
      if (this.imageExtensions[entry.extension]) items.push({ key: 'image', label: '图片查看器', icon: '/assets/icons/image.png' })
      if (this.videoExtensions[entry.extension]) items.push({ key: 'video', label: '视频播放器', icon: '/assets/icons/video.png' })
      if (this.videoExtensions[entry.extension]) items.push({ key: 'standalone-video', label: '独立播放器（测试）', icon: '/assets/icons/apps.png' })
      if (entry.extension === 'AMR') items.push({ key: 'amr', label: '安装 AMR 应用', icon: '/assets/icons/package.png' })
      if (entry.extension === 'SH') items.push({ key: 'shell', label: '运行脚本', icon: '/assets/icons/code.png' })
      items.push({ key: 'text-preview', label: '文本查看器', icon: '/assets/icons/description.png' })
      return items
    },
    menuOpItems() {
      const entry = this.selectedEntry
      if (!entry || this.tab !== 'local') return []
      const items = [
        { key: 'copy', label: '复制', icon: '/assets/icons/file.png' },
        { key: 'move', label: '移动', icon: '/assets/icons/arrow_upward.png' },
        { key: 'rename', label: '重命名', icon: '/assets/icons/edit.png' },
        { key: 'delete', label: '删除', icon: '/assets/icons/remove.png' }
      ]
      if (!entry.isDirectory && (entry.extension === 'TXT' || entry.extension === 'EPUB' || entry.extension === 'UMD')) {
        items.push({ key: 'shelf', label: '加入书架', icon: '/assets/icons/menu_book.png' })
      }
      if (!entry.isDirectory && this.imageExtensions[entry.extension]) {
        items.push({ key: 'wallpaper', label: '设为桌面壁纸', icon: '/assets/icons/image.png' })
      }
      if (this.clipboardPath) items.push({ key: 'paste', label: '粘贴到此处', icon: '/assets/icons/description.png' })
      return items
    },
    menuHeight() {
      const groups = (this.menuOpenItems.length > 0 ? 1 : 0) + (this.menuOpItems.length > 0 ? 1 : 0)
      const rows = this.menuOpenItems.length + this.menuOpItems.length
      if (rows === 0) return '110px'
      const height = 20 + groups * 44 + rows * 80
      return Math.min(height, 430) + 'px'
    }
  },
  methods: {
    onShow() {
      this.initializePage()
      if (this.tab === 'notifications') this.refreshNotifications()
    },
    onHide() {
      if (this.lastPathRestored) this.saveLastPath()
    },
    onUnload() {
      this.StopNoticeTimer()
    },
    onDestroy() {
      this.StopNoticeTimer()
    },
    initializePage() {
      if (this.initialLoadPromise) return this.initialLoadPromise
      const task = withTimeout((async () => {
        try {
          await fs.mkdir('/userdisk/HyperApps_Root/bin')
          await fs.mkdir('/userdisk/HyperApps_Root/config/org.coratech.hyperfile')
          await fs.mkdir('/userdisk/HyperApps_Root/storage')
          await fs.mkdir('/userdisk/HyperApps_Root/temp')
        } catch (e) {}
        try { await fs.mkdir(UPLOAD_DIR) } catch (e) {}
        if (!this.lastPathRestored) {
          await this.restoreLastPath()
          this.lastPathRestored = true
        }
        await Promise.all([this.RefreshStatus(), this.refreshLocal(), this.refreshNotifications()])
      })(), 20000, '页面数据加载')
      this.initialLoadPromise = task
      task.then(
        () => { if (this.initialLoadPromise === task) this.initialLoadPromise = null },
        (error) => {
          console.log('[HyperFile][e7pro] 初始加载失败:', error)
          if (this.initialLoadPromise === task) this.initialLoadPromise = null
        }
      )
      return task
    },
    showToast(message) {
      this.toast = message
      this.$page.setTimeout(() => { this.toast = '' }, 3000)
    },
    formatSize(size) {
      const value = Number(size) || 0
      if (value < 1024) return value + ' B'
      if (value < 1024 * 1024) return (value / 1024).toFixed(1) + ' KB'
      return (value / (1024 * 1024)).toFixed(1) + ' MB'
    },
    iconFor(entry) {
      return iconPathForName(entry ? entry.name : '', entry ? entry.isDirectory : false)
    },
    switchTab(next) {
      this.menuVisible = false
      this.tab = next
      if (next === 'local') this.refreshLocal()
      if (next === 'notifications') {
        this.refreshNotifications()
        this.StartNoticeTimer()
        return
      }
      this.StopNoticeTimer()
    },
    RefreshCurrent() {
      this.menuVisible = false
      if (this.tab === 'local') this.refreshLocal()
      else if (this.tab === 'notifications') this.refreshNotifications()
      else if (this.tab === 'settings') this.RefreshStatus()
      else this.showToast('已刷新')
    },
    async restoreLastPath() {
      try {
        const raw = await fs.readFile(LAST_PATH_FILE)
        const state = JSON.parse(String(raw || ''))
        const path = normalizePath(state && state.path)
        await fs.readdir(path)
        this.currentPath = path
      } catch (e) {
        this.currentPath = '/'
      }
    },
    async saveLastPath() {
      try {
        await fs.mkdir(DATA_DIR)
        await fs.writeFile(LAST_PATH_FILE, JSON.stringify({ path: this.currentPath }))
      } catch (e) {
        console.log('[HyperFile][e7pro] 保存上次目录失败:', e)
      }
    },
    async refreshLocal() {
      this.localLoading = true
      this.localError = ''
      try {
        const raw = await fs.readdir(this.currentPath, { withFileTypes: true })
        const result = []
        for (let i = 0; i < (raw || []).length; i++) {
          const item = raw[i]
          const name = item && item.name ? item.name : String(item || '')
          if (!name || name === '.' || name === '..') continue
          const path = item && item.path ? item.path : joinPath(this.currentPath, name)
          let directory = isDirectory(item)
          let size = 0
          try {
            const stat = await fs.stat(path)
            if (stat) {
              if (typeof stat.isDirectory === 'function') directory = stat.isDirectory()
              else if (typeof stat.isDirectory === 'boolean') directory = stat.isDirectory
              size = Number(stat.size) || 0
            }
          } catch (e) {}
          const dot = name.lastIndexOf('.')
          const extension = dot > 0 ? name.slice(dot + 1).toUpperCase() : ''
          result.push({ name, path, isDirectory: directory, size, extension })
        }
        result.sort((a, b) => {
          if (a.isDirectory !== b.isDirectory) return a.isDirectory ? -1 : 1
          return a.name.localeCompare(b.name)
        })
        this.entries = result
        if (this.selectedEntry) {
          const current = result.find(entry => entry.path === this.selectedEntry.path)
          this.selectedEntry = current || null
        }
      } catch (e) {
        this.entries = []
        this.localError = e && e.message ? e.message : String(e)
      } finally {
        this.localLoading = false
      }
    },
    GoParent() {
      if (this.tab !== 'local') return
      if (!this.currentPath || this.currentPath === '/') {
        this.showToast('已在根目录')
        return
      }
      let path = this.currentPath
      while (path.length > 1 && path.charAt(path.length - 1) === '/') path = path.slice(0, -1)
      const index = path.lastIndexOf('/')
      this.currentPath = index <= 0 ? '/' : path.slice(0, index)
      this.selectedEntry = null
      this.menuVisible = false
      this.saveLastPath()
      this.refreshLocal()
    },
    TapEntry(entry) {
      if (this.selectedEntry && this.selectedEntry.path === entry.path) {
        if (entry.isDirectory) {
          this.EnterDirectory(entry)
        } else {
          this.selectedEntry = null
        }
        return
      }
      this.selectedEntry = entry
    },
    EnterDirectory(entry) {
      if (!entry || !entry.path) return
      this.currentPath = normalizePath(entry.path)
      this.selectedEntry = null
      this.menuVisible = false
      this.saveLastPath()
      this.refreshLocal()
    },
    OpenSelectedEntry() {
      const entry = this.selectedEntry
      if (!entry || !entry.path) {
        this.showToast('请先选择文件')
        return
      }
      if (entry.isDirectory) {
        this.EnterDirectory(entry)
        return
      }
      if (this.textExtensions[entry.extension]) this.selectOpenWith('read')
      else if (this.imageExtensions[entry.extension]) this.selectOpenWith('image')
      else if (this.videoExtensions[entry.extension]) this.selectOpenWith('video')
      else if (entry.extension === 'AMR') this.selectOpenWith('amr')
      else if (entry.extension === 'SH') this.selectOpenWith('shell')
      else this.selectOpenWith('text-preview')
    },
    ToggleOnScreenMenu() {
      if (this.tab !== 'local') {
        this.showToast('请切回文件浏览使用文件菜单')
        return
      }
      this.menuVisible = !this.menuVisible
    },
    HandleOpenOption(item) {
      this.menuVisible = false
      const entry = this.selectedEntry
      if (!entry) return
      if (item.key === 'enter') {
        this.EnterDirectory(entry)
        return
      }
      this.selectOpenWith(item.key)
    },
    HandleMenuOperation(item) {
      this.menuVisible = false
      if (!this.selectedEntry && item.key !== 'paste') return
      if (item.key === 'copy') this.CopyToClipboard()
      else if (item.key === 'paste') this.PasteFromClipboard()
      else if (item.key === 'move') this.BeginMove()
      else if (item.key === 'rename') this.OpenRename()
      else if (item.key === 'delete') this.OpenDelete()
      else if (item.key === 'shelf') this.AddToShelf()
      else if (item.key === 'wallpaper') this.SetAsDesktopWallpaper()
    },
    selectOpenWith(type) {
      const entry = this.selectedEntry
      if (!entry || !entry.path) return
      this.menuVisible = false
      if (type === 'read') {
        this.openReader(entry)
      } else if (type === 'text-preview') {
        $falcon.navTo('file-text', { path: entry.path, name: entry.name, extension: entry.extension, size: entry.size })
      } else if (type === 'image') {
        $falcon.navTo('image-viewer', { path: entry.path, name: entry.name })
      } else if (type === 'video') {
        $falcon.navTo('video-player', { path: entry.path, name: entry.name })
      } else if (type === 'standalone-video') {
        $falcon.navTo('falcon://8026111800000010/video-player', { path: entry.path, name: entry.name })
      } else if (type === 'amr') {
        this.pendingInstallPath = entry.path
        this.pendingInstallInfo = null
        this.pendingInstallInfoError = ''
        this.installInfoLoading = true
        this.showInstallConfirm = true
        this.loadPendingAmrInfo(entry.path)
      } else if (type === 'shell') {
        this.pendingScriptPath = entry.path
        this.showScriptConfirm = true
      }
    },
    openReader(entry) {
      if (!entry || !entry.path) {
        this.showToast('文件路径无效')
        return
      }
      setReaderTarget(entry.path, entry.name, null)
      $falcon.navTo('reader', { path: entry.path, name: entry.name })
    },
    openApp(app) {
      if (!app) return
      if (app.action === 'desktop') $falcon.navTo('desktop')
      else if (app.action === 'shelf') $falcon.navTo('shelf')
      else if (app.action === 'standalone-reader') $falcon.navTo('falcon://8026111800000011/shelf')
      else if (app.action === 'component-manager') $falcon.navTo('component-manager')
      else if (app.action === 'app-store-settings') $falcon.navTo('app-store-settings')
      else if (app.action === 'app-update') $falcon.navTo('app-update')
    },
    OpenAbout() {
      $falcon.navTo('app-update')
    },
    ShowSelectedProperties() {
      if (this.tab !== 'local') return
      if (!this.selectedEntry) {
        this.showToast('请先选择文件')
        return
      }
      this.showProperties = true
    },
    async loadPendingAmrInfo(path) {
      try {
        const native = await import('hyperfile_local_ops').then((m) => m.default || m)
        const info = await native.amrInfo(path)
        if (this.pendingInstallPath === path) this.pendingInstallInfo = info
      } catch (e) {
        if (this.pendingInstallPath === path) {
          this.pendingInstallInfoError = '读取应用信息失败：' + (e && e.message ? e.message : e)
        }
      } finally {
        if (this.pendingInstallPath === path) this.installInfoLoading = false
      }
    },
    async InstallLocalAmr() {
      if (this.installInfoLoading) return
      const path = this.pendingInstallPath
      this.showInstallConfirm = false
      if (!path) return
      try {
        const native = await import('hyperfile_local_ops').then((m) => m.default || m)
        if (this.isPendingSelfUpdate) {
          const task = await native.updateAmr(path)
          this.showToast('HyperFile 自更新已启动')
          this.showTaskResult(native, task.taskId, 'HyperFile 自更新')
          return
        }
        const task = await native.installAmr(path)
        this.showToast('安装任务已启动')
        this.showTaskResult(native, task.taskId, 'AMR 安装')
      } catch (e) {
        this.showToast('启动安装失败：' + (e && e.message ? e.message : e))
      }
    },
    async showTaskResult(native, taskId, title) {
      this.scriptResultTitle = title
      this.scriptResultText = '正在运行…'
      this.scriptRunning = true
      this.showScriptResult = true
      try {
        for (let i = 0; i < 600; i++) {
          const result = await native.taskStatus(taskId)
          this.scriptResultText = (result.output || '（无输出）') +
            (result.running ? '\n\n运行中…' : '\n\n退出码：' + result.exitCode)
          if (!result.running) {
            this.scriptRunning = false
            return
          }
          await new Promise((resolve) => this.$page.setTimeout(resolve, 500))
        }
        this.scriptRunning = false
        this.scriptResultText += '\n\n等待超时；任务可能仍在运行。'
      } catch (e) {
        this.scriptRunning = false
        this.scriptResultText = '读取任务结果失败：' + (e && e.message ? e.message : e)
      }
    },
    async RunShellScript() {
      const path = this.pendingScriptPath
      this.showScriptConfirm = false
      if (!path) return
      try {
        const native = await import('hyperfile_local_ops').then((m) => m.default || m)
        const task = await native.runScript(path)
        this.showTaskResult(native, task.taskId, path)
      } catch (e) {
        this.showToast('启动脚本失败：' + (e && e.message ? e.message : e))
      }
    },
    async AddToShelf() {
      const entry = this.selectedEntry
      if (!entry) return
      this.showToast('正在生成分页缓存…')
      try {
        await loadReaderSettings()
        const book = await addBook(entry.path, entry.name, getReaderSettings())
        this.showToast('已加入书架并保存原件：共 ' + book.pageCount + ' 页')
      } catch (e) {
        this.showToast('加入书架失败：' + (e && e.message ? e.message : e))
      }
    },
    async SetAsDesktopWallpaper() {
      const entry = this.selectedEntry
      if (!entry || entry.isDirectory || !entry.path) return
      try {
        const ext = String(entry.extension || 'jpg').toLowerCase()
        const configDir = '/userdisk/HyperApps_Root/config/org.coratech.hyperfile'
        await fs.mkdir(configDir)
        const destination = configDir + '/desktop-wallpaper.' + ext
        if (await fs.exists(destination)) await fs.rm(destination)
        await copyPath(entry.path, destination)
        const oldExtensions = ['jpg', 'jpeg', 'png', 'webp', 'bmp', 'gif']
        for (let i = 0; i < oldExtensions.length; i++) {
          const candidate = configDir + '/desktop-wallpaper.' + oldExtensions[i]
          if (candidate === destination) continue
          if (await fs.exists(candidate)) {
            try { await fs.rm(candidate) } catch (e) {}
          }
        }
        await fs.writeFile(configDir + '/desktop.json', JSON.stringify({ wallpaper: destination }))
        this.showToast('已设为桌面壁纸')
      } catch (e) {
        this.showToast('设置壁纸失败：' + (e && e.message ? e.message : e))
      }
    },
    CopyToClipboard() {
      const entry = this.selectedEntry
      if (!entry) return
      this.clipboardPath = entry.path
      this.clipboardName = entry.name
      this.clipboardIsDirectory = !!entry.isDirectory
      this.showToast('已复制到剪贴板：' + entry.name)
    },
    async PasteFromClipboard() {
      const source = this.clipboardPath
      if (!source) return
      try {
        const sourceParentIndex = source.lastIndexOf('/')
        const sourceParent = normalizePath(sourceParentIndex <= 0 ? '/' : source.slice(0, sourceParentIndex))
        const destination = normalizePath(joinPath(this.currentPath, this.clipboardName))
        if (sourceParent === normalizePath(this.currentPath)) {
          this.showToast('源项目已经在当前文件夹')
          return
        }
        if (this.clipboardIsDirectory && (destination === source || destination.indexOf(source + '/') === 0)) {
          this.showToast('不能把文件夹复制到自身内部')
          return
        }
        if (await fs.exists(destination)) {
          this.showToast('目标位置已有同名项目')
          return
        }
        await copyPath(source, destination)
        this.showToast('已粘贴到当前目录')
        this.refreshLocal()
      } catch (e) {
        this.showToast('粘贴失败：' + (e && e.message ? e.message : e))
      }
    },
    async BeginMove() {
      if (!this.selectedEntry) return
      this.movingEntry = this.selectedEntry
      this.moveTargetPath = normalizePath(this.currentPath)
      this.showMovePicker = true
      await this.loadMoveDirectories()
    },
    async loadMoveDirectories() {
      const generation = ++this.moveLoadGeneration
      const targetPath = normalizePath(this.moveTargetPath)
      this.moveLoading = true
      this.moveError = ''
      try {
        const raw = await fs.readdir(targetPath, { withFileTypes: true })
        const directories = []
        for (let i = 0; i < (raw || []).length; i++) {
          if (generation !== this.moveLoadGeneration) return
          const item = raw[i]
          const name = item && item.name ? item.name : String(item || '')
          if (!name || name === '.' || name === '..') continue
          const path = normalizePath(item && item.path ? item.path : joinPath(targetPath, name))
          let directory = isDirectory(item)
          if (!directory) {
            try {
              const stat = await fs.stat(path)
              directory = !!(stat && (typeof stat.isDirectory === 'function' ? stat.isDirectory() : stat.isDirectory))
            } catch (e) {}
          }
          if (directory) directories.push({ name, path })
        }
        if (generation !== this.moveLoadGeneration) return
        directories.sort((a, b) => a.name.localeCompare(b.name))
        this.moveDirectories = directories
      } catch (e) {
        if (generation !== this.moveLoadGeneration) return
        this.moveDirectories = []
        this.moveError = '读取文件夹失败：' + (e && e.message ? e.message : e)
      } finally {
        if (generation === this.moveLoadGeneration) this.moveLoading = false
      }
    },
    async openMoveFolder(folder) {
      if (this.moveLoading || !folder || !folder.path) return
      this.moveTargetPath = normalizePath(folder.path)
      await this.loadMoveDirectories()
    },
    async moveTargetUp() {
      if (this.moveLoading || this.moveTargetPath === '/') return
      const index = this.moveTargetPath.lastIndexOf('/')
      this.moveTargetPath = index <= 0 ? '/' : this.moveTargetPath.slice(0, index)
      await this.loadMoveDirectories()
    },
    cancelMove() {
      this.moveLoadGeneration++
      this.showMovePicker = false
      this.moveDirectories = []
      this.moveLoading = false
      this.moveError = ''
      this.movingEntry = null
    },
    async ConfirmMove() {
      const entry = this.movingEntry
      if (!entry || this.moveLoading) return
      const source = normalizePath(entry.path)
      const target = normalizePath(this.moveTargetPath)
      const sourceParentIndex = source.lastIndexOf('/')
      const sourceParent = normalizePath(sourceParentIndex <= 0 ? '/' : source.slice(0, sourceParentIndex))
      if (target === sourceParent) {
        this.moveError = '项目已经位于此文件夹'
        return
      }
      if (entry.isDirectory && (target === source || target.indexOf(source + '/') === 0)) {
        this.moveError = '不能把文件夹移动到自身内部'
        return
      }
      const destination = normalizePath(joinPath(target, entry.name))
      try {
        if (await fs.exists(destination)) {
          this.moveError = '目标文件夹已有同名项目，请选择其他位置'
          return
        }
        await renamePath(source, destination)
        if (this.clipboardPath === source) {
          this.clipboardPath = ''
          this.clipboardName = ''
          this.clipboardIsDirectory = false
        }
        this.cancelMove()
        this.selectedEntry = null
        await this.refreshLocal()
        this.showToast('已移动 ' + entry.name)
      } catch (e) {
        this.moveError = '移动失败：' + (e && e.message ? e.message : e)
      }
    },
    onRenameInput(event) { this.renameValue = readInputValue(event, this.renameValue) },
    OpenRename() {
      const entry = this.selectedEntry
      if (!entry) return
      this.renameValue = entry.name
      this.showRename = true
    },
    CancelRename() {
      this.showRename = false
    },
    async ConfirmRename() {
      const entry = this.selectedEntry
      const name = String(this.renameValue == null ? '' : this.renameValue).trim()
      this.CancelRename()
      if (!entry || !name || name.indexOf('/') >= 0) {
        this.showToast('文件名不合法')
        return
      }
      if (name === entry.name) return
      try {
        const dir = entry.path.slice(0, entry.path.lastIndexOf('/'))
        const destination = normalizePath(joinPath(dir || '/', name))
        if (await fs.exists(destination)) {
          this.showToast('目标位置已有同名项目')
          return
        }
        await renamePath(entry.path, destination)
        this.showToast('已重命名为 ' + name)
        this.refreshLocal()
      } catch (e) {
        this.showToast('重命名失败：' + (e && e.message ? e.message : e))
      }
    },
    OpenDelete() {
      this.showDelete = true
    },
    async ConfirmDelete() {
      const entry = this.selectedEntry
      this.showDelete = false
      if (!entry) return
      try {
        await fs.rm(entry.path)
        this.showToast('已删除 ' + entry.name)
        this.refreshLocal()
      } catch (e) {
        this.showToast('删除失败：' + (e && e.message ? e.message : e))
      }
    },
    async RefreshStatus() {
      try {
        const http = await getHttp()
        const st = await http.status()
        this.running = !!st.running
      } catch (e) {}
    },
    async EnableADB() {
      try {
        const http = await getHttp()
        await http.enableAdb()
        this.showToast('ADB 已开启')
      } catch (e) {
        this.showToast('开启 ADB 失败：' + (e && e.message ? e.message : e))
      }
    },
    async RunDiagnostics() {
      try {
        const http = await getHttp()
        const d = await http.diagnose()
        const yesNo = (value) => value === true ? '是' : (value === false ? '否' : '未知')
        this.diagnosticLines = [
          { label: '执行文件', value: d.path || '' },
          { label: '文件存在', value: yesNo(d.exists) },
          { label: '普通文件', value: yesNo(d.regularFile) },
          { label: '可执行', value: yesNo(d.executable) },
          { label: '权限', value: d.mode ? '0' + Number(d.mode).toString(8) : '未知' },
          { label: '文件大小', value: String(d.size || 0) + ' bytes' },
          { label: 'ELF 32 位', value: yesNo(d.elf32) },
          { label: 'ARM 架构', value: yesNo(d.arm) + ' (e_machine=' + String(d.elfMachine || 0) + ')' },
          { label: '检查错误', value: String(d.errno || 0) + ' / ' + (d.error || '') },
          { label: '挂载点', value: d.mountPoint || '未知' },
          { label: '挂载参数', value: d.mountOptions || '未知' },
          { label: 'noexec', value: d.noexec === 1 ? '是' : (d.noexec === 0 ? '否' : '无法读取') },
          { label: 'httpd.log', value: d.log || '空' }
        ]
        this.showDiagnostics = true
      } catch (e) {
        this.showToast('诊断失败：' + (e && e.message ? e.message : e))
      }
    },
    async refreshNotifications() {
      try {
        this.notifications = await getNotifications()
      } catch (e) {
        this.notifications = []
      }
    },
    StartNoticeTimer() {
      if (this.noticeTimer) return
      this.noticeTimer = this.$page.setInterval(() => {
        if (this.tab === 'notifications') this.refreshNotifications()
      }, 800)
    },
    StopNoticeTimer() {
      if (this.noticeTimer) {
        this.$page.clearTimer(this.noticeTimer)
        this.noticeTimer = null
      }
    },
    async removeNotificationItem(id) {
      await removeNotification(id)
      this.refreshNotifications()
    },
    async clearCompleted() {
      await clearCompletedNotifications()
      this.refreshNotifications()
    },
    stateText(status) {
      return status === 'active' ? '进行中' : (status === 'failed' ? '失败' : '已完成')
    }
  }
}
</script>

<style lang="less">
@import '../../styles/material.less';

.e7pro-page { width:100%; height:100%; flex-direction:column; background-color:#000000; position:relative; overflow:hidden; }

.e7pro-topbar { width:100%; height:100px; padding:10px; flex-direction:row; align-items:center; justify-content:space-between; flex-shrink:0; }
.e7pro-title-wrap { height:70px; flex:1; min-width:0; padding:15px 0px; flex-direction:row; align-items:center; justify-content:flex-start; }
.e7pro-title { color:#FFFFFF; font-size:25px; font-family:"MiSans", "Mi Sans", sans-serif; font-weight:330; lines:1; text-overflow:ellipsis; }
.e7pro-actions { flex-direction:row; align-items:center; justify-content:flex-end; flex-shrink:0; padding:10px; }
.e7pro-round { width:60px; height:60px; margin-left:10px; border-radius:999px; background-color:rgba(255,255,255,0.2); align-items:center; justify-content:center; }
.e7pro-round-active { background-color:rgba(255,255,255,0.38); }
.e7pro-round-icon { width:30px; height:30px; object-fit:contain; }

.e7pro-card-area { width:100%; height:0; flex:1; min-height:0; padding:0px 10px; flex-direction:column; }
.e7pro-card { width:100%; height:0; flex:1; min-height:0; padding:10px 10px 130px 10px; background-color:rgba(255,255,255,0.1); border-radius:20px; flex-direction:column; }
.e7pro-card-head { width:100%; height:80px; padding:10px 20px; flex-direction:row; align-items:center; justify-content:space-between; flex-shrink:0; }
.e7pro-card-head-left { flex-direction:row; align-items:center; padding:4px 0px; flex:1; min-width:0; }
.e7pro-card-head-icon { width:45px; height:45px; object-fit:contain; margin-right:10px; flex-shrink:0; }
.e7pro-card-head-title { color:#FFFFFF; font-size:28px; font-family:"MiSans", "Mi Sans", sans-serif; font-weight:330; lines:1; text-overflow:ellipsis; }
.e7pro-card-info { width:60px; height:60px; border-radius:999px; background-color:rgba(255,255,255,0.2); align-items:center; justify-content:center; flex-shrink:0; margin-left:10px; }
.e7pro-info-icon { width:40px; height:40px; object-fit:contain; opacity:0.8; }

.e7pro-body { width:100%; height:0; flex:1; min-height:0; flex-direction:column; }
.e7pro-list { width:100%; height:0; flex:1; flex-direction:column; }
.e7pro-status { flex:1; align-items:center; justify-content:center; flex-direction:column; }
.e7pro-empty-text { color:rgba(255,255,255,0.6); font-size:20px; }
.e7pro-error-text { color:#FF8A80; font-size:18px; padding:0px 16px; }

.e7pro-row { width:100%; min-height:84px; padding:10px 12px; margin-bottom:2px; flex-direction:row; align-items:center; border-radius:16px; background-color:rgba(255,255,255,0.06); flex-shrink:0; }
.e7pro-row-selected { background-color:rgba(255,255,255,0.22); }
.e7pro-row-icon { width:40px; height:40px; margin-right:14px; object-fit:contain; flex-shrink:0; }
.e7pro-row-copy { flex:1; min-width:0; flex-direction:column; justify-content:center; }
.e7pro-row-name { color:#FFFFFF; font-size:20px; font-family:"MiSans", "Mi Sans", sans-serif; lines:1; text-overflow:ellipsis; }
.e7pro-row-meta { margin-top:4px; color:rgba(255,255,255,0.6); font-size:14px; lines:1; text-overflow:ellipsis; }
.e7pro-row-chevron { width:20px; height:20px; margin-left:10px; opacity:0.5; flex-shrink:0; }
.e7pro-row-action { color:rgba(255,255,255,0.75); font-size:16px; margin-left:10px; flex-shrink:0; }

.e7pro-section { margin:10px 8px 6px 8px; color:rgba(255,255,255,0.55); font-size:15px; flex-shrink:0; }
.e7pro-set-row { width:100%; min-height:76px; padding:10px 14px; margin-bottom:2px; flex-direction:row; align-items:center; border-radius:16px; background-color:rgba(255,255,255,0.06); flex-shrink:0; }
.e7pro-set-copy { flex:1; min-width:0; flex-direction:column; }
.e7pro-set-name { color:#FFFFFF; font-size:18px; }
.e7pro-set-desc { margin-top:3px; color:rgba(255,255,255,0.6); font-size:13px; }
.e7pro-set-value { color:rgba(255,255,255,0.8); font-size:14px; margin-left:10px; }

.e7pro-notice-card { margin-bottom:10px; padding:14px; border-radius:16px; background-color:rgba(255,255,255,0.08); flex-direction:column; flex-shrink:0; }
.e7pro-notice-head { flex-direction:row; align-items:center; }
.e7pro-notice-title { flex:1; color:#FFFFFF; font-size:18px; font-weight:bold; lines:1; text-overflow:ellipsis; }
.e7pro-notice-state { color:rgba(255,255,255,0.6); font-size:13px; }
.e7pro-notice-message { margin-top:6px; color:rgba(255,255,255,0.7); font-size:14px; }
.e7pro-notice-track { height:8px; margin-top:10px; border-radius:4px; background-color:rgba(255,255,255,0.15); overflow:hidden; }
.e7pro-notice-fill { height:8px; border-radius:4px; background-color:#8AB4F8; }
.e7pro-notice-foot { margin-top:8px; flex-direction:row; align-items:center; justify-content:space-between; }
.e7pro-notice-percent { color:rgba(255,255,255,0.6); font-size:13px; }
.e7pro-notice-remove { color:#8AB4F8; font-size:14px; }
.e7pro-notice-clear { height:64px; margin-top:4px; margin-bottom:10px; border-radius:16px; align-items:center; justify-content:center; background-color:rgba(255,255,255,0.1); }
.e7pro-notice-clear-label { color:#FFFFFF; font-size:17px; }

.e7pro-bottom { position:absolute; left:0px; right:0px; bottom:0px; height:120px; padding:10px 20px; flex-direction:row; align-items:center; justify-content:center; }
.e7pro-nav-capsule { height:100px; flex:1; padding:10px 14px; flex-direction:row; align-items:center; justify-content:center; background-color:rgba(255,255,255,0.1); border-radius:999px; }
.e7pro-nav-single { width:112px; height:100px; margin-left:10px; padding:10px; flex-direction:row; align-items:center; justify-content:center; background-color:rgba(255,255,255,0.1); border-radius:999px; flex-shrink:0; }
.e7pro-nav-single-active { background-color:rgba(255,255,255,0.22); }
.e7pro-nav-item { width:72px; height:72px; padding:8px; flex-direction:column; align-items:center; justify-content:center; flex-shrink:0; }
.e7pro-nav-item-active { background-color:rgba(255,255,255,0.16); border-radius:999px; }
.e7pro-nav-icon { width:32px; height:32px; object-fit:contain; }
.e7pro-nav-label { margin-top:4px; color:rgba(255,255,255,0.65); font-size:14px; font-family:"MiSans", "Mi Sans", sans-serif; font-weight:330; lines:1; }
.e7pro-nav-label-active { color:#FFFFFF; }

.e7pro-menu { position:absolute; left:179px; top:93px; width:290px; padding:10px; z-index:40; background-color:rgba(255,255,255,0.2); border-radius:20px; flex-direction:column; }
.e7pro-menu-scroll { width:100%; height:0; flex:1; flex-direction:column; }
.e7pro-menu-group { margin:2px 10px 4px 10px; color:rgba(255,255,255,0.65); font-size:15px; flex-shrink:0; }
.e7pro-menu-item { width:100%; height:70px; padding:10px; margin-bottom:10px; flex-direction:row; align-items:center; flex-shrink:0; }
.e7pro-menu-icon { width:34px; height:34px; margin-right:10px; object-fit:contain; flex-shrink:0; }
.e7pro-menu-label { color:#FFFFFF; font-size:28px; font-family:"MiSans", "Mi Sans", sans-serif; font-weight:330; lines:1; text-overflow:ellipsis; flex:1; }
.e7pro-menu-empty { margin:10px; color:rgba(255,255,255,0.75); font-size:20px; }
.e7pro-input { width:100%; height:76px; padding:10px 20px; border-radius:18px; background-color:rgba(255,255,255,0.12); color:#FFFFFF; font-size:24px; flex-shrink:0; }
</style>
